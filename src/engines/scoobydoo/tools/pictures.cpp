// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo commands for the pictures, and for drawing and
// playing a scene from the scripts (docs/engines/scoobydoo/games/jinx/formats/mmfw.md,
// systems/scripts.md).

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/detection.h"
#include "engines/scoobydoo/formats/pictures.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/formats/sounds.h"
#include "engines/scoobydoo/game/scene_player.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::scoobydoo;
using namespace reluva::tool;

bool fails(const Error &e) {
    if (e)
        std::fprintf(stderr, "%s\n", e.message.c_str());
    return bool(e);
}

bool savePng(const image::Image &img, const char *path) {
    if (!writeFile(path, image::encodePng(img))) {
        std::fprintf(stderr, "cannot write %s\n", path);
        return false;
    }
    return true;
}

// One picture, named or numbered, as a PNG.
int cmdPicture(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmp-picture <file> <entry> <file.png>\n");
        return 2;
    }
    PictureFile file;
    if (fails(file.open(argv[2])))
        return 1;
    const int byName = file.resources().find(argv[3]);
    const size_t index = byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[3], nullptr, 10));
    image::Image img;
    if (fails(file.read(index, img)))
        return 1;
    const PictureInfo &info = file.pictures()[index];
    std::printf("#%zu %s: %d by %d, kind %u, flags %u%s\n", index, file.resources().entries()[index].name.c_str(),
                img.w, img.h, info.kind, info.flags, info.unpackedSize ? ", packed" : "");
    return savePng(img, argv[4]) ? 0 : 1;
}

// Every picture in the files read and drawn: how many did, and any that didn't.
int cmdPictureCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmp-check <file>...\n");
        return 2;
    }
    int bad = 0;
    for (int a = 2; a < argc; a++) {
        PictureFile file;
        if (fails(file.open(argv[a])))
            return 1;
        size_t drawn = 0;
        for (size_t i = 0; i < file.pictures().size(); i++) {
            image::Image img;
            if (Error e = file.read(i, img)) {
                std::printf("%s: #%zu %s\n", argv[a], i, e.message.c_str());
                bad++;
            } else {
                drawn++;
            }
        }
        std::printf("%s: %zu of %zu pictures drawn\n", argv[a], drawn, file.pictures().size());
    }
    return bad ? 1 : 0;
}

// The scripts and both pictures files of a game folder, and the pictures
// read so far.
struct Game {
    ScriptFile scripts;
    PictureFile hd;
    PictureFile cd;
    SoundFile hdSounds;
    SoundFile cdSounds;
    SoundTables soundTables;
    std::map<std::pair<uint16_t, uint16_t>, image::Image> cache;

    bool open(const char *folderName) {
        const std::filesystem::path folder = folderName;
        const auto scriptsPath = fs::findFile(folder, "Mummy.mms");
        const auto hdPath = fs::findFile(folder, "HD.MMP");
        const auto cdPath = fs::findFile(folder, std::string(kCdFolder) + "Mummy.MMP");
        if (!scriptsPath || !hdPath || !cdPath) {
            std::fprintf(stderr, "%s needs Mummy.mms, HD.MMP and %sMummy.MMP\n", folderName, kCdFolder);
            return false;
        }
        return !fails(scripts.open(*scriptsPath)) && !fails(hd.open(*hdPath)) && !fails(cd.open(*cdPath));
    }

    // The sounds too, and the program's tables to decode them, for the lines.
    bool openSounds(const char *folderName) {
        const std::filesystem::path folder = folderName;
        const auto hdPath = fs::findFile(folder, "HD.MMA");
        const auto cdPath = fs::findFile(folder, std::string(kCdFolder) + "Mummy.MMA");
        const auto exe = fs::findFile(folder, "Scooby.exe");
        if (!hdPath || !cdPath || !exe) {
            std::fprintf(stderr, "%s needs HD.MMA, %sMummy.MMA and Scooby.exe\n", folderName, kCdFolder);
            return false;
        }
        return !fails(hdSounds.open(*hdPath)) && !fails(cdSounds.open(*cdPath)) &&
               !fails(readSoundTables(*exe, soundTables));
    }

    const SoundFile &sounds(const ResourceRef &line) const {
        return line.file == hdSounds.fileNumber() ? hdSounds : cdSounds;
    }

    ScenePlayer::LineSound lineSound(const ResourceRef &line) const {
        const SoundFile &file = sounds(line);
        if (line.index >= file.sounds().size())
            return {};
        SoundEntry entry;
        if (fails(file.readEntry(line.index, entry)))
            return {};
        return {file.sounds()[line.index].milliseconds(), std::move(entry.lips)};
    }

    // Adds a line to a track of one channel at the sounds' rate, from `at` milliseconds.
    bool addLine(const SceneLine &line, std::vector<int16_t> &track) const {
        audio::Sound sound;
        if (fails(sounds(line.line).decode(line.line.index, soundTables, sound)))
            return false;
        const auto first = size_t(uint64_t(line.at) * kSoundRate / 1000);
        const auto channels = size_t(sound.channels);
        for (size_t i = 0; i < sound.frames() && first + i < track.size(); ++i) {
            int sum = 0;
            for (size_t c = 0; c < channels; ++c)
                sum += sound.samples[i * channels + c];
            const int mixed = track[first + i] + sum / int(channels);
            track[first + i] = int16_t(std::clamp(mixed, -32768, 32767));
        }
        return true;
    }

    // A scene's entry, by name or number.
    size_t scene(const char *name) const {
        const int byName = scripts.find(name);
        return byName >= 0 ? size_t(byName) : size_t(std::strtoul(name, nullptr, 10));
    }

    const image::Image *picture(const ResourceRef &ref) {
        const auto key = std::make_pair(ref.file, ref.index);
        if (auto it = cache.find(key); it != cache.end())
            return &it->second;
        const PictureFile *file = ref.file == hd.fileNumber() ? &hd : ref.file == cd.fileNumber() ? &cd : nullptr;
        image::Image img;
        if (!file) {
            std::fprintf(stderr, "No pictures file %u\n", ref.file);
            return nullptr;
        }
        if (fails(file->read(ref.index, img)))
            return nullptr;
        return &(cache[key] = std::move(img));
    }

    // The background with the pieces over it, in their order.
    bool draw(const ResourceRef &background, const std::vector<ScenePiece> &pieces, image::Image &out) {
        const image::Image *back = picture(background);
        if (!back)
            return false;
        Surface screen;
        screen.create(back->w, back->h, PixelFormat::kRGBA32);
        image::blit(screen, *back, 0, 0);
        for (const ScenePiece &p : pieces) {
            const image::Image *img = picture(p.picture);
            if (!img)
                return false;
            image::blit(screen, *img, p.x, p.y);
        }
        out.w = screen.w;
        out.h = screen.h;
        out.rgba = std::move(screen.pixels);
        return true;
    }
};

// A scene, named or numbered, drawn from the scripts as it stands before
// anything moves, with what it drew.
int cmdScene(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mms-scene <game folder> <scene> <file.png>\n");
        return 2;
    }
    Game game;
    if (!game.open(argv[2]))
        return 1;
    const size_t index = game.scene(argv[3]);
    SceneStill still;
    if (fails(readSceneStill(game.scripts, index, still)))
        return 1;
    std::printf("%s: background %u in file %u\n", game.scripts.entries()[index].name.c_str(), still.background.index,
                still.background.file);
    for (const ScenePiece &p : still.pieces)
        std::printf("  depth %u at %d,%d: picture %u in file %u (%s)\n", p.depth, p.x, p.y, p.picture.index,
                    p.picture.file, p.from.c_str());
    image::Image out;
    if (!game.draw(still.background, still.pieces, out))
        return 1;
    return savePng(out, argv[4]) ? 0 : 1;
}

// A scene played for a time, as frames: frame0000.png on, one for each
// step at the rate asked, with a sequence run from the start if asked, and
// what it did that isn't drawn. The sequence's lines are heard in
// lines.wav, as long as the frames.
int cmdScenePlay(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mms-scene-play <game folder> <scene> <folder> "
                             "[seconds] [frames a second] [sequence]\n");
        return 2;
    }
    Game game;
    if (!game.open(argv[2]) || !game.openSounds(argv[2]))
        return 1;
    const double seconds = argc > 5 ? std::strtod(argv[5], nullptr) : 5.0;
    const double rate = argc > 6 ? std::strtod(argv[6], nullptr) : 12.0;
    if (seconds <= 0 || rate <= 0) {
        std::fprintf(stderr, "the time and the rate must be more than 0\n");
        return 2;
    }
    ScenePlayer scene;
    if (fails(scene.open(game.scripts, game.scene(argv[3]))))
        return 1;
    if (argc > 7 &&
        fails(scene.run(game.scene(argv[7]), [&game](const ResourceRef &line) { return game.lineSound(line); })))
        return 1;
    std::error_code ec;
    std::filesystem::create_directories(argv[4], ec);
    const int frames = int(seconds * rate);
    std::vector<int16_t> track(size_t(frames / rate * kSoundRate), 0);
    uint32_t played = 0; // in milliseconds
    for (int f = 0; f < frames; ++f) {
        const auto due = uint32_t(f * 1000.0 / rate);
        scene.advance(due - played);
        played = due;
        for (const std::string &n : scene.takeNotes())
            std::printf("%s\n", n.c_str());
        for (const SceneLine &line : scene.takeLines())
            if (!game.addLine(line, track))
                return 1;
        image::Image out;
        if (!game.draw(scene.background(), scene.pieces(), out))
            return 1;
        char name[32];
        std::snprintf(name, sizeof name, "frame%04d.png", f);
        if (!savePng(out, (std::filesystem::path(argv[4]) / name).string().c_str()))
            return 1;
    }
    if (argc > 7) {
        audio::Sound lines;
        lines.rate = kSoundRate;
        lines.channels = 1;
        lines.samples = std::move(track);
        const std::filesystem::path wav = std::filesystem::path(argv[4]) / "lines.wav";
        if (!writeFile(wav, audio::encodePcmWav(lines))) {
            std::fprintf(stderr, "cannot write %s\n", wav.string().c_str());
            return 1;
        }
    }
    std::printf("%d frames in %s%s\n", frames, argv[4], argc > 7 ? ", and the lines in lines.wav" : "");
    return 0;
}

const Commands kCommands(
    "scoobydoo",
    {
        {"mmp-picture", "<file> <entry> <file.png>", "a picture from a pictures file, named or numbered, as a PNG",
         cmdPicture},
        {"mmp-check", "<file>...", "whether every picture in the files can be drawn", cmdPictureCheck},
        {"mms-scene", "<game folder> <scene> <file.png>",
         "a scene, named or numbered, drawn from the scripts as it stands before anything moves", cmdScene},
        {"mms-scene-play", "<game folder> <scene> <folder> [seconds] [frames a second] [sequence]",
         "a scene, named or numbered, played for a time (5 s at 12 a second unless asked) as PNG frames, with a "
         "sequence run in it and its lines in lines.wav",
         cmdScenePlay},
    });

} // namespace
