// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Hasbro Classic Games commands for what the files hold:
// pictures, menus, sounds and movies, each read through to its end.

#include "audio/wav.h"
#include "common/md5.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/hasbroclassic/formats/texts.h"
#include "engines/hasbroclassic/game/game_files.h"
#include "video/smacker.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::hasbroclassic;
using namespace reluva::tool;

int fail(const std::string &why) {
    std::fprintf(stderr, "%s\n", why.c_str());
    return 1;
}

// Unpacks every picture of each file, or one picture into a PNG.
int cmdPictures(int argc, char **argv) {
    if (argc != 3 && argc != 6) {
        std::fprintf(stderr, "usage: reluva-tool hasbroclassic pictures <game folder> [<file> <picture> <out.png>]\n");
        return 2;
    }
    GameFiles files;
    if (Error e = files.open(argv[2]))
        return fail(e.message);
    Error why;
    image::Image img;
    if (argc == 6) {
        const PictureFile *file = files.pictures(argv[3], &why);
        if (!file)
            return fail(why.message);
        if (Error e = file->decode(size_t(parseNumber(argv[4])), files.palette(), img))
            return fail(e.message);
        return writeFile(argv[5], image::encodePng(img)) ? 0 : fail(std::string("cannot write ") + argv[5]);
    }
    size_t total = 0;
    for (const std::string &path : files.pictureFiles()) {
        const PictureFile *file = files.pictures(path, &why);
        if (!file)
            return fail(path + ": " + why.message);
        Md5 sum;
        for (size_t i = 0; i < file->pictures().size(); ++i) {
            if (Error e = file->decode(i, files.palette(), img))
                return fail(path + ": " + e.message);
            sum.update(img.rgba.data(), img.rgba.size());
        }
        std::printf("%-32s %4zu  %s\n", path.c_str(), file->pictures().size(), sum.hexDigest().c_str());
        total += file->pictures().size();
    }
    std::printf("%zu pictures in %zu files\n", total, files.pictureFiles().size());
    return 0;
}

int cmdMenus(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool hasbroclassic menus <game folder>\n");
        return 2;
    }
    GameFiles files;
    if (Error e = files.open(argv[2]))
        return fail(e.message);
    size_t parts = 0;
    for (const Menu &menu : files.menus().menus) {
        std::printf("%s: menu %d, type %d, area %d (%s), picture %d\n", menu.file.c_str(), menu.id, menu.type,
                    menu.area, menuPictureFile(menu).c_str(), menu.picture);
        for (const MenuPart &part : menu.parts) {
            std::string pictures;
            for (const int p : part.pictures)
                pictures += " " + std::to_string(p);
            std::printf("  part %d, type %d, font %d%s, pictures%s, share %d, sound %d  %s\n", part.id, part.type,
                        part.font, part.active ? "" : ", not active", pictures.c_str(), part.share, part.sound,
                        part.text.c_str());
        }
        parts += menu.parts.size();
    }
    std::printf("%zu menus, %zu parts, %zu fonts\n", files.menus().menus.size(), parts, files.fonts().size());
    return 0;
}

// Unpacks every sound, or one into a WAV file.
int cmdSounds(int argc, char **argv) {
    const bool noCd = argc == 4 && std::string(argv[3]) == "-no-cd";
    if (argc != 3 && argc != 5 && !noCd) {
        std::fprintf(stderr, "usage: reluva-tool hasbroclassic sounds <game folder> [-no-cd | <name> <out.wav>]\n"
                             "  -no-cd: without the CD's music\n");
        return 2;
    }
    GameFiles files;
    if (Error e = files.open(argv[2], !noCd))
        return fail(e.message);
    size_t missing = 0;
    for (const GameSound &s : files.sounds()) {
        if (argc == 5 && !text::equalsIgnoreCase(s.name, argv[3]))
            continue;
        if (argc != 5 && s.file.empty() && files.soundBank().sounds()[size_t(s.entry)].separate) {
            std::printf("%4d  %-20s isn't there\n", s.entry + 1, s.name.c_str());
            ++missing;
            continue;
        }
        audio::Sound sound;
        if (Error e = files.decodeSound(s, sound))
            return fail(s.name + ": " + e.message);
        if (argc == 5)
            return writeFile(argv[4], audio::encodePcmWav(sound)) ? 0 : fail(std::string("cannot write ") + argv[4]);
        Md5 sum;
        for (const int16_t v : sound.samples) {
            const uint8_t bytes[] = {uint8_t(uint16_t(v)), uint8_t(uint16_t(v) >> 8)};
            sum.update(bytes, sizeof bytes);
        }
        std::printf("%4s  %-20s %6.2f s  %s\n", s.entry < 0 ? "-" : std::to_string(s.entry + 1).c_str(), s.name.c_str(),
                    double(sound.frames()) / sound.rate, sum.hexDigest().c_str());
    }
    if (argc == 5)
        return fail(std::string("there's no sound ") + argv[3]);
    std::string text;
    if (Error e = files.readText("Data/charsound.dat", text))
        return fail(e.message);
    for (const CharacterSound &s : readCharacterSounds(text)) {
        const auto &entries = files.soundBank().sounds();
        if (size_t(s.sound) > entries.size())
            return fail("charsound.dat has a sound that isn't there: " + std::to_string(s.sound));
        std::printf("character %d, expression %d: %s\n", s.character, s.expression,
                    entries[size_t(s.sound) - 1].name.c_str());
    }
    std::printf("%zu sounds, %zu of them not there\n", files.sounds().size(), missing);
    return 0;
}

int cmdMovies(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool hasbroclassic movies <game folder>\n");
        return 2;
    }
    GameFiles files;
    if (Error e = files.open(argv[2]))
        return fail(e.message);
    for (const std::string &path : files.movies()) {
        std::vector<uint8_t> bytes;
        if (Error e = files.read(path, bytes))
            return fail(e.message);
        smacker::Decoder movie;
        if (!movie.load(std::make_unique<MemoryReadStream>(std::move(bytes))))
            return fail(path + " doesn't read as a Smacker movie");
        std::printf("%-40s %d by %d, %d frames, %.1f s%s\n", path.c_str(), movie.width(), movie.height(),
                    movie.frameCount(), movie.frameCount() * double(movie.frameMicros()) / 1e6,
                    movie.hasAudio() ? ", with sound" : "");
    }
    std::printf("%zu movies\n", files.movies().size());
    return 0;
}

const Commands
    kCommands("hasbroclassic",
              {
                  {"pictures", "<game folder> [<file> <picture> <out.png>]",
                   "unpack every picture of the .obj and .spr files, with a checksum of each file's; or one, as a PNG",
                   cmdPictures},
                  {"menus", "<game folder>", "list the menus' scripts, each part with its pictures and text", cmdMenus},
                  {"sounds", "<game folder> [-no-cd | <name> <out.wav>]",
                   "unpack every sound, with its length and checksum, and list which each character makes; or one, "
                   "as a WAV",
                   cmdSounds},
                  {"movies", "<game folder>", "list the CD's movies, with their size and length", cmdMovies},
              });

} // namespace
