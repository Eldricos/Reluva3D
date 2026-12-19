// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo commands for the pictures, and for drawing and
// playing a scene from the scripts (docs/engines/scoobydoo/games/jinx/formats/mmp.md,
// systems/scripts.md).

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/detection.h"
#include "engines/scoobydoo/formats/films.h"
#include "engines/scoobydoo/formats/pictures.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/formats/sounds.h"
#include "engines/scoobydoo/game/game_data.h"
#include "engines/scoobydoo/game/scene_player.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <optional>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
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

// Adds a sound, its channels as one, to a track of one channel at the
// sounds' rate, from `at` milliseconds.
void mix(const audio::Sound &sound, uint32_t at, std::vector<int16_t> &track) {
    const auto first = size_t(uint64_t(at) * kSoundRate / 1000);
    const auto channels = size_t(sound.channels);
    for (size_t i = 0; i < sound.frames() && first + i < track.size(); ++i) {
        int sum = 0;
        for (size_t c = 0; c < channels; ++c)
            sum += sound.samples[i * channels + c];
        const int mixed = track[first + i] + sum / int(channels);
        track[first + i] = int16_t(std::clamp(mixed, -32768, 32767));
    }
}

// A scene's entry, by name or number, or -1 with a message.
int sceneEntry(const GameData &game, const char *name) {
    const int index = game.entry(name);
    if (index < 0)
        std::fprintf(stderr, "No entry %s\n", name);
    return index;
}

// A scene, named or numbered, drawn from the scripts as it stands before
// anything moves, with what it drew.
int cmdScene(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mms-scene <game folder> <scene> <file.png>\n");
        return 2;
    }
    GameData game;
    if (fails(game.open(argv[2])))
        return 1;
    const int index = sceneEntry(game, argv[3]);
    SceneStill still;
    if (index < 0 || fails(readSceneStill(game.scripts(), size_t(index), still)))
        return 1;
    std::printf("%s: background %u in file %u\n", game.scripts().entries()[size_t(index)].name.c_str(),
                still.background.index, still.background.file);
    for (const ScenePiece &p : still.pieces)
        std::printf("  depth %u at %d,%d: picture %u in file %u (%s)\n", p.depth, p.x, p.y, p.picture.index,
                    p.picture.file, p.from.c_str());
    image::Image out;
    if (fails(game.drawScene(still.background, still.pieces, out)))
        return 1;
    return savePng(out, argv[4]) ? 0 : 1;
}

// Sets a flag, gives an item, sets a variable or puts the toolbar up, as
// `flag-3`, `item-11`, `variable-3-1` or `toolbar-up` asks, before
// mms-scene-play starts.
bool setState(ScenePlayer &scene, const std::string &what) {
    unsigned n = 0;
    int value = 0;
    char end = 0;
    if (std::sscanf(what.c_str(), "flag-%u%c", &n, &end) == 1)
        scene.setFlag(n, true);
    else if (std::sscanf(what.c_str(), "item-%u%c", &n, &end) == 1)
        scene.setItem(n, true);
    else if (std::sscanf(what.c_str(), "variable-%u-%d%c", &n, &value, &end) == 2)
        scene.setVariable(n, value);
    else if (what == "toolbar-up")
        scene.setToolbarUp(true);
    else
        return false;
    return true;
}

// Starts what mms-scene-play is asked to: a sequence by its name or
// number, the first arrival, coming in from a place, an exit taken, a
// click or an item used, on a thing or at a point.
bool start(GameData &game, ScenePlayer &scene, const std::string &what, const ScenePlayer::LineInfo &lineInfo,
           const ScenePlayer::FilmLength &filmLength) {
    unsigned place = 0;
    unsigned level = 0;
    unsigned item = 0;
    unsigned number = 0;
    char target[8] = {};
    char end = 0;
    int x = 0;
    int y = 0;
    const ScenePlayer::PictureOf pictureOf = [&game](const ResourceRef &p) { return game.picture(p); };
    if (std::sscanf(what.c_str(), "at-%d-%d%c", &x, &y, &end) == 2 ||
        std::sscanf(what.c_str(), "use-%u-at-%d-%d%c", &item, &x, &y, &end) == 3) {
        if (!scene.clickAt(x, y, pictureOf, what[0] == 'u' ? std::optional<uint32_t>(item) : std::nullopt))
            std::printf("nothing plays\n");
    } else if (std::sscanf(what.c_str(), "snack-at-%d-%d%c", &x, &y, &end) == 2) {
        if (!scene.takeSnack())
            std::printf("no Scooby Snack to give\n");
        else if (!scene.clickAt(x, y, pictureOf))
            std::printf("nothing plays\n");
    } else if (std::sscanf(what.c_str(), "help-at-%d-%d%c", &x, &y, &end) == 2) {
        scene.setHelping(true);
        (void)scene.clickAt(x, y, pictureOf);
    } else if (what == "arrival") {
        if (!scene.arrive(std::nullopt, true)) {
            std::fprintf(stderr, "the scene has no first arrival\n");
            return false;
        }
    } else if (std::sscanf(what.c_str(), "from-%u%c", &place, &end) == 1) {
        if (!scene.arrive(place, false))
            std::printf("nothing plays coming in from place %u\n", place);
    } else if (std::sscanf(what.c_str(), "to-%u-%u%c", &place, &level, &end) == 2 ||
               std::sscanf(what.c_str(), "to-%u%c", &place, &end) == 1) {
        if (scene.tryFright(uint8_t(std::min(level, 2u))))
            std::printf("the fright plays in place of the exit\n");
        else if (!scene.leave(place))
            std::printf("nothing plays going out to place %u\n", place);
    } else if (std::sscanf(what.c_str(), "click-%7[a-z]-%u%c", target, &number, &end) == 2 ||
               std::sscanf(what.c_str(), "use-%u-%7[a-z]-%u%c", &item, target, &number, &end) == 3) {
        SceneEvent event;
        event.what = what[0] == 'u' ? SceneEvent::kItemUsed : SceneEvent::kClick;
        event.item = item;
        const std::string on = target;
        if (on == "object") {
            event.target = SceneEvent::kObject;
            event.object = number;
        } else if (on == "person") {
            event.target = SceneEvent::kPerson;
            event.person = number;
        } else if (on == "exit") {
            event.target = SceneEvent::kExit;
            event.place = number;
        } else {
            std::fprintf(stderr, "%s: give an object, a person or an exit\n", what.c_str());
            return false;
        }
        if (!scene.happen(event))
            std::printf("no logic statement holds for %s\n", what.c_str());
    } else {
        const int sequence = sceneEntry(game, what.c_str());
        if (sequence < 0 || fails(scene.run(size_t(sequence), lineInfo, filmLength)))
            return false;
    }
    return true;
}

// A scene played for a time, as frames: frame0000.png on, one for each
// step at the rate asked, with a sequence run from the start if asked (or
// the scene's first arrival, its entrance, or an exit taken), and what it
// did that isn't drawn. Its films are drawn over the whole
// screen while they play, and its lines and films are heard in
// sound.wav, as long as the frames.
int cmdScenePlay(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(
            stderr,
            "usage: reluva-tool scoobydoo mms-scene-play <game folder> <scene> <folder> "
            "[seconds] [frames a second] [sequence | arrival | from-<place> | to-<place>[-<level>] | click-<what>-<n> | use-<item>-<what>-<n> | at-<x>-<y> | use-<item>-at-<x>-<y> | help-at-<x>-<y> | snack-at-<x>-<y>] [flag-<n> | item-<n> | variable-<n>-<value> | toolbar-up...]\n");
        return 2;
    }
    GameData game;
    if (fails(game.open(argv[2])) || fails(game.soundsError()))
        return 1;
    const double seconds = argc > 5 ? std::strtod(argv[5], nullptr) : 5.0;
    const double rate = argc > 6 ? std::strtod(argv[6], nullptr) : 12.0;
    if (seconds <= 0 || rate <= 0) {
        std::fprintf(stderr, "the time and the rate must be more than 0\n");
        return 2;
    }
    ScenePlayer scene;
    const int index = sceneEntry(game, argv[3]);
    if (index < 0 || fails(scene.open(game.scripts(), size_t(index))))
        return 1;
    const ScenePlayer::LineInfo lineInfo = [&game](const ResourceRef &line) { return game.lineSound(line); };
    const ScenePlayer::FilmLength filmLength = [&game](const ResourceRef &film) { return game.filmLength(film); };
    scene.setSounds(lineInfo, filmLength);
    for (int i = 8; i < argc; ++i)
        if (!setState(scene, argv[i])) {
            std::fprintf(stderr, "%s: give flag-<n>, item-<n>, variable-<n>-<value> or toolbar-up\n", argv[i]);
            return 2;
        }
    // The toolbar shows the state set, as the game's does when it makes the scene.
    scene.refillToolbar();
    if (argc > 7 && !start(game, scene, argv[7], lineInfo, filmLength))
        return 1;
    std::error_code ec;
    std::filesystem::create_directories(argv[4], ec);
    const int frames = int(seconds * rate);
    std::vector<int16_t> track(size_t(frames / rate * kSoundRate), 0);
    uint32_t played = 0; // in milliseconds
    FilmPlayer film;
    for (int f = 0; f < frames; ++f) {
        const auto due = uint32_t(f * 1000.0 / rate);
        scene.advance(due - played);
        played = due;
        for (const std::string &n : scene.takeNotes())
            std::printf("%s\n", n.c_str());
        for (const SceneLine &line : scene.takeLines()) {
            audio::Sound sound;
            if (fails(game.decodeSound(line.line, sound)))
                return 1;
            mix(sound, line.at, track);
        }
        for (const SceneFilm &started : scene.takeFilms()) {
            const FilmInfo *info = nullptr;
            std::vector<uint8_t> bytes;
            audio::Sound sound;
            if (fails(game.readFilm(started.film, info, bytes)) || fails(game.decodeFilmSound(started.film, sound)) ||
                fails(film.open(*info, std::move(bytes))))
                return 1;
            mix(sound, started.at, track);
        }
        image::Image out;
        if (scene.film()) {
            if (fails(film.seek(scene.filmTime())))
                return 1;
            out = film.frame();
        } else if (fails(game.drawScene(scene.background(),
                                        scene.pieces([&game](const ResourceRef &p) { return game.picture(p); }),
                                        out))) {
            return 1;
        }
        char name[32];
        std::snprintf(name, sizeof name, "frame%04d.png", f);
        if (!savePng(out, (std::filesystem::path(argv[4]) / name).string().c_str()))
            return 1;
    }
    {
        audio::Sound lines;
        lines.rate = kSoundRate;
        lines.channels = 1;
        lines.samples = std::move(track);
        const std::filesystem::path wav = std::filesystem::path(argv[4]) / "sound.wav";
        if (!writeFile(wav, audio::encodePcmWav(lines))) {
            std::fprintf(stderr, "cannot write %s\n", wav.string().c_str());
            return 1;
        }
    }
    std::printf("%d frames in %s, and the lines and films in sound.wav\n", frames, argv[4]);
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
        {"mms-scene-play",
         "<game folder> <scene> <folder> [seconds] [frames a second] [sequence | arrival | from-<place> | to-<place>[-<level>] | click-<what>-<n> | use-<item>-<what>-<n> | at-<x>-<y> | use-<item>-at-<x>-<y> | help-at-<x>-<y> | snack-at-<x>-<y>] [flag-<n> | item-<n> | variable-<n>-<value> | toolbar-up...]",
         "a scene, named or numbered, played for a time (5 s at 12 a second unless asked) as PNG frames, with a "
         "sequence run in it, its first arrival, its entrance from a place, an exit taken to one at level 0 to 2 "
         "(0 unless asked), which may play its fright, or a click or an item used on an object, a person or an exit, "
         "or at a point, as its logic statements pick, with the flags, items and variables given; its films shown, and its lines "
         "and films' sound in sound.wav",
         cmdScenePlay},
    });

} // namespace
