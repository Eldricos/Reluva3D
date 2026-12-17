// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo commands for the films
// (docs/engines/scoobydoo/games/jinx/formats/mmfw.md, The films' entries).

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/formats/films.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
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

bool openTable(const std::filesystem::path &folder, SoundBytesTable &table) {
    const auto exe = fs::findFile(folder, "Scooby.exe");
    if (!exe) {
        std::fprintf(stderr, "%s has no Scooby.exe, whose table the films' sound needs\n", folder.string().c_str());
        return false;
    }
    return !fails(readSoundBytesTable(*exe, table));
}

// Plays a film through, at `fps` frames a second: `frame` is given each
// frame as shown then, and `shown` how many the film showed.
template<typename Frame>
Error playFilm(const FilmInfo &info, std::vector<uint8_t> bytes, int fps, size_t &shown, Frame frame) {
    FilmDecoder film;
    if (Error e = film.open(info, std::move(bytes)))
        return e;
    image::Image picture;
    size_t written = 0;
    shown = 0;
    bool more = true;
    if (Error e = film.next(more))
        return e;
    while (more) {
        film.picture(picture);
        ++shown;
        if (Error e = film.next(more))
            return e;
        // This frame shows until the next one's time, or for a frame at the end.
        const uint64_t until = more ? film.time() : film.time() + 1000 / uint64_t(fps);
        for (; fps > 0 && written * 1000 < until * uint64_t(fps); ++written)
            if (Error e = frame(written, picture))
                return e;
    }
    return {};
}

// One film, named or numbered, as PNG frames at a steady rate, and its sound.
int cmdFilm(int argc, char **argv) {
    if (argc < 6) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmf-film <game folder> <file> <entry> <folder> "
                             "[frames a second]\n");
        return 2;
    }
    SoundBytesTable table{};
    if (!openTable(argv[2], table))
        return 1;
    FilmFile file;
    if (fails(file.open(argv[3])))
        return 1;
    const int byName = file.resources().find(argv[4]);
    const size_t index = byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[4], nullptr, 10));
    if (index >= file.films().size()) {
        std::fprintf(stderr, "%s has no film %s\n", argv[3], argv[4]);
        return 1;
    }
    const int fps = argc > 6 ? std::atoi(argv[6]) : 12;
    if (fps <= 0) {
        std::fprintf(stderr, "frames a second must be above 0\n");
        return 2;
    }
    const std::filesystem::path folder = argv[5];
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    std::vector<uint8_t> bytes;
    if (fails(file.resources().read(index, bytes)))
        return 1;
    const FilmInfo &info = file.films()[index];
    audio::Sound sound;
    if (fails(decodeFilmSound(info, bytes, table, sound)))
        return 1;
    size_t shown = 0;
    size_t written = 0;
    const Error e = playFilm(info, bytes, fps, shown, [&](size_t n, const image::Image &picture) {
        char name[32];
        std::snprintf(name, sizeof name, "frame%04zu.png", n);
        written = n + 1;
        if (!writeFile(folder / name, image::encodePng(picture)))
            return Error::fail("cannot write " + (folder / name).string());
        return Error{};
    });
    if (fails(e))
        return 1;
    if (!writeFile(folder / "sound.wav", audio::encodePcmWav(sound))) {
        std::fprintf(stderr, "cannot write %s\n", (folder / "sound.wav").string().c_str());
        return 1;
    }
    std::printf("%s: %zu frames shown, %zu tracks, %.1f s of sound; %zu frames in %s at %d a second, the sound in "
                "sound.wav\n",
                file.resources().entries()[index].name.c_str(), shown, info.trackCount(),
                double(sound.frames()) / sound.rate, written, folder.string().c_str(), fps);
    return 0;
}

// Every film in the files played through and its sound decoded.
int cmdFilmCheck(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmf-check <game folder> <file>...\n");
        return 2;
    }
    SoundBytesTable table{};
    if (!openTable(argv[2], table))
        return 1;
    int bad = 0;
    for (int a = 3; a < argc; a++) {
        FilmFile file;
        if (fails(file.open(argv[a])))
            return 1;
        size_t good = 0;
        for (size_t i = 0; i < file.films().size(); i++) {
            std::vector<uint8_t> bytes;
            Error e = file.resources().read(i, bytes);
            audio::Sound sound;
            if (!e)
                e = decodeFilmSound(file.films()[i], bytes, table, sound);
            size_t shown = 0;
            if (!e)
                e = playFilm(file.films()[i], bytes, 0, shown, [](size_t, const image::Image &) { return Error{}; });
            if (e) {
                std::printf("%s: %s: %s\n", argv[a], file.resources().entries()[i].name.c_str(), e.message.c_str());
                bad++;
                continue;
            }
            good++;
        }
        std::printf("%s: %zu of %zu films played through\n", argv[a], good, file.films().size());
    }
    return bad ? 1 : 0;
}

const Commands kCommands("scoobydoo",
                         {
                             {"mmf-film", "<game folder> <file> <entry> <folder> [frames a second]",
                              "a film from a films file, named or numbered, as PNG frames (12 a second unless asked) "
                              "and its sound as sound.wav",
                              cmdFilm},
                             {"mmf-check", "<game folder> <file>...",
                              "whether every film in the files can be played through", cmdFilmCheck},
                         });

} // namespace
