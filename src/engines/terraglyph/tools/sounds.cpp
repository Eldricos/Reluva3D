// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's TerraGlyph commands for the sound files
// (docs/engines/terraglyph/formats/sounds.md).

#include "audio/wav.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/terraglyph/formats/sounds.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::terraglyph;
using namespace reluva::tool;

bool fails(const Error &e) {
    if (e)
        std::fprintf(stderr, "%s\n", e.message.c_str());
    return bool(e);
}

// Every sound's name, size and header, as a table.
int cmdList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph dat-list <file>\n");
        return 2;
    }
    SoundFile file;
    if (fails(file.open(argv[2])))
        return 1;
    std::printf("%5s %10s %9s %5s %2s %3s %4s %5s %4s  %s\n", "entry", "offset", "bytes", "rate", "ch", "vol", "loop",
                "lips", "/s", "name");
    int bad = 0;
    for (size_t i = 0; i < file.entries().size(); i++) {
        const SoundFileEntry &e = file.entries()[i];
        SoundHeader h;
        if (Error err = file.readHeader(i, h)) {
            std::printf("%5zu %10u  %s\n", i, e.offset, err.message.c_str());
            bad++;
            continue;
        }
        std::printf("%5zu %10u %9u %5u %2u %3u %4s %5zu %4u  %s\n", i, e.offset, h.bytes, h.rate, h.channels, h.volume,
                    h.loops ? "yes" : "", h.lips.size(), h.lipRate, e.name.c_str());
    }
    std::printf("%zu sounds, %d unreadable\n", file.entries().size(), bad);
    return bad ? 1 : 0;
}

// One sound, named or numbered, as a WAVE file, with its lips listed.
int cmdSound(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph dat-sound <file> <entry> <file.wav> [-played]\n");
        return 2;
    }
    SoundFile file;
    if (fails(file.open(argv[2])))
        return 1;
    const int byName = file.find(argv[3]);
    const size_t index = byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[3], nullptr, 10));
    const bool played = argc > 5 && std::strcmp(argv[5], "-played") == 0;
    SoundHeader header;
    audio::Sound sound;
    if (fails(file.readHeader(index, header)) ||
        fails(file.readSound(index, played ? SoundSamples::kPlayed : SoundSamples::kWritten, sound)))
        return 1;
    if (!writeFile(argv[4], audio::encodePcmWav(sound))) {
        std::fprintf(stderr, "can't write %s\n", argv[4]);
        return 1;
    }
    std::printf("%s: %u Hz, %u channel%s, %.2f s%s, %zu lip shapes at %u a second:", file.entries()[index].name.c_str(),
                header.rate, header.channels, header.channels == 1 ? "" : "s",
                double(sound.frames()) / double(header.rate), header.loops ? ", loops" : "", header.lips.size(),
                header.lipRate);
    for (uint8_t lip : header.lips)
        std::printf(" %u", lip);
    std::printf("\n");
    return 0;
}

const Commands kCommands("terraglyph",
                         {
                             {"dat-list", "<file>", "a sound file's sounds, with their headers", cmdList},
                             {"dat-sound", "<file> <entry> <file.wav> [-played]",
                              "a sound, named or numbered, as a WAVE file; -played gives the samples as the game reads "
                              "them",
                              cmdSound},
                         });

} // namespace
