// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Starfleet Academy commands for one file of a game's data.

#include "audio/wav.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/stacademy/formats/scripts.h"
#include "engines/stacademy/formats/sounds.h"
#include "engines/stacademy/formats/strings.h"
#include "engines/stacademy/formats/systems.h"
#include "engines/stacademy/game/game_files.h"
#include "engines/stacademy/game/saves.h"
#include "image/image.h"
#include "video/interplay_mve.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stacademy;
using namespace reluva::tool;

bool fails(const Error &e) {
    if (e)
        std::fprintf(stderr, "%s\n", e.message.c_str());
    return bool(e);
}

// The game in `folder`, and the file `name` of it.
bool readGameFile(const char *folder, const char *name, Bytes &out) {
    GameFiles files;
    return !fails(files.open(folder)) && !fails(files.read(name, out));
}

int writeFile(const char *path, const Bytes &data) {
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    file.close();
    return file ? 0 : int(fails(Error::fail(std::string("can't write ") + path)));
}

int cmdList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stacademy list <game folder> [part]\n");
        return 2;
    }
    GameFiles files;
    if (fails(files.open(argv[2])))
        return 1;
    const std::string part = argc > 3 ? normalizeArchiveName(argv[3]) : "";
    for (const std::string &name : files.names())
        if (normalizeArchiveName(name).find(part) != std::string::npos)
            std::printf("%s\n", name.c_str());
    return 0;
}

int cmdExtract(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool stacademy extract <game folder> <name> <file>\n");
        return 2;
    }
    Bytes data;
    return readGameFile(argv[2], argv[3], data) ? writeFile(argv[4], data) : 1;
}

int cmdSound(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool stacademy sound <game folder> <name> <file.wav>\n");
        return 2;
    }
    Bytes data;
    audio::Sound sound;
    if (!readGameFile(argv[2], argv[3], data) || fails(decodeGameSound(data.data(), data.size(), sound)))
        return 1;
    std::printf("%zu samples, %d channel%s, %d Hz\n", sound.frames(), sound.channels, sound.channels == 1 ? "" : "s",
                sound.rate);
    return writeFile(argv[4], audio::encodePcmWav(sound));
}

// One frame of a film as a picture, and with a name for it, its sound.
int cmdFilm(int argc, char **argv) {
    if (argc < 6) {
        std::fprintf(stderr, "usage: reluva-tool stacademy film <game folder> <name> <frame> <file.png> [file.wav]\n");
        return 2;
    }
    Bytes data;
    mve::Decoder film;
    if (!readGameFile(argv[2], argv[3], data) || fails(film.open(std::make_unique<MemoryReadStream>(std::move(data)))))
        return 1;
    const int wanted = std::atoi(argv[4]);
    Surface shown;
    while (!film.endOfVideo()) {
        const int before = film.framesDecoded();
        if (fails(film.decodeNextFrame()))
            return 1;
        if (film.framesDecoded() > before && before == wanted)
            film.toSurface(shown);
    }
    audio::Sound sound;
    sound.rate = film.audioRate();
    sound.channels = film.audioStereo() ? 2 : 1;
    sound.samples = film.takeAudio();
    std::printf("%dx%d, %d frames of %u us, %zu samples, %d channel%s, %d Hz\n", film.width(), film.height(),
                film.framesDecoded(), film.frameMicros(), sound.frames(), sound.channels,
                sound.channels == 1 ? "" : "s", sound.rate);
    if (shown.pixels.empty())
        return int(fails(Error::fail("the film has no such frame")));
    image::Image picture;
    picture.w = shown.w;
    picture.h = shown.h;
    picture.rgba = std::move(shown.pixels);
    if (writeFile(argv[5], image::encodePng(picture)))
        return 1;
    return argc > 6 ? writeFile(argv[6], audio::encodePcmWav(sound)) : 0;
}

// A script's instructions, a table's strings or a star system's bodies.
int cmdShow(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool stacademy show <game folder> <name>\n");
        return 2;
    }
    Bytes data;
    if (!readGameFile(argv[2], argv[3], data))
        return 1;
    const std::string extension = normalizeArchiveName(extensionOf(argv[3]));
    if (extension == ".int" && isScript(data.data(), data.size())) {
        Script script;
        if (fails(readScript(data.data(), data.size(), script)))
            return 1;
        for (const std::string &line : disassemble(script))
            std::printf("%s\n", line.c_str());
    } else if (extension == ".sdb") {
        std::vector<std::string> strings;
        if (fails(readStrings(data.data(), data.size(), strings)))
            return 1;
        for (size_t i = 0; i < strings.size(); ++i)
            std::printf("%4zu %s\n", i, strings[i].c_str());
    } else if (extension == ".sys") {
        StarSystem system;
        if (fails(readSystem(data.data(), data.size(), system)))
            return 1;
        std::printf("%s\nplace", system.name.c_str());
        for (const uint32_t value : system.place)
            std::printf(" %u", value);
        std::printf("\n");
        for (const SystemBody &body : system.bodies)
            std::printf("%-6s %-24s %-14s at %g %g %g, %u %u, %g %g %g %g %g %g\n", bodyKindName(body.kind),
                        body.name.c_str(), body.object.c_str(), double(body.position[0]), double(body.position[1]),
                        double(body.position[2]), body.values[0], body.values[1], double(body.movement[0]),
                        double(body.movement[1]), double(body.movement[2]), double(body.movement[3]),
                        double(body.movement[4]), double(body.movement[5]));
    } else {
        std::fwrite(data.data(), 1, data.size(), stdout);
    }
    return 0;
}

int cmdSave(int argc, char **argv) {
    if (argc != 3 && argc < 5) {
        std::fputs("usage: reluva-tool stacademy save <saved game> [<new file> name=value...]\n", stderr);
        return 2;
    }
    Bytes bytes;
    std::vector<SavedVariable> variables;
    if (!readFile(argv[2], bytes) || !readSave(bytes, variables)) {
        std::fprintf(stderr, "%s isn't a saved game\n", argv[2]);
        return 1;
    }
    if (argc == 3) {
        for (const SavedVariable &variable : variables)
            std::printf("%-24s %-12s %s\n", variable.name.c_str(), variable.value().c_str(), variable.script.c_str());
        return 0;
    }
    for (int a = 4; a < argc; ++a) {
        const std::string change = argv[a];
        const size_t equals = change.find('=');
        const auto variable = std::find_if(variables.begin(), variables.end(),
                                           [&](const SavedVariable &v) { return v.name == change.substr(0, equals); });
        if (equals == std::string::npos || variable == variables.end() ||
            !variable->setValue(change.substr(equals + 1))) {
            std::fprintf(stderr, "no such variable, or not a value for it: %s\n", change.c_str());
            return 1;
        }
    }
    return writeFile(argv[3], writeSave(variables));
}

const Commands
    kCommands("stacademy",
              {
                  {"list", "<game folder> [part]",
                   "list every file, those in the archives too, or those with `part` in their names", cmdList},
                  {"extract", "<game folder> <name> <file>", "write a file from the archives to disk", cmdExtract},
                  {"sound", "<game folder> <name> <file.wav>", "decode a sound", cmdSound},
                  {"film", "<game folder> <name> <frame> <file.png> [file.wav]",
                   "decode a film: one frame, counted from 0, and its sound", cmdFilm},
                  {"show", "<game folder> <name>",
                   "print a script's instructions, a table's strings, a star system's bodies, or a text", cmdShow},
                  {"save", "<saved game> [<new file> name=value...]",
                   "list a saved game's variables, or write a copy with some of them changed", cmdSave},
              });

} // namespace
