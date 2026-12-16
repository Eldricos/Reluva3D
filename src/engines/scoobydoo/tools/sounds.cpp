// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo commands for the sounds
// (docs/engines/scoobydoo/games/jinx/formats/mmfw.md, The sounds' entries).

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/formats/sounds.h"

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

bool openTable(const std::filesystem::path &folder, SoundBytesTable &table) {
    const auto exe = fs::findFile(folder, "Scooby.exe");
    if (!exe) {
        std::fprintf(stderr, "%s has no Scooby.exe, whose table the sounds need\n", folder.string().c_str());
        return false;
    }
    return !fails(readSoundBytesTable(*exe, table));
}

// One sound, named or numbered, as a WAVE file, with its lips listed.
int cmdSound(int argc, char **argv) {
    if (argc < 6) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mma-sound <game folder> <file> <entry> <file.wav>\n");
        return 2;
    }
    SoundBytesTable table;
    if (!openTable(argv[2], table))
        return 1;
    SoundFile file;
    if (fails(file.open(argv[3])))
        return 1;
    const int byName = file.resources().find(argv[4]);
    const size_t index = byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[4], nullptr, 10));
    SoundEntry entry;
    if (fails(file.readEntry(index, entry)))
        return 1;
    const SoundInfo &info = file.sounds()[index];
    std::printf("%s: %s, %d channel%s, %u ms, %zu lip shapes:", file.resources().entries()[index].name.c_str(),
                info.codec() == SoundCodec::kEpac ? "EPAC" : "SoundBytes", info.channels(),
                info.channels() == 1 ? "" : "s", info.milliseconds(), entry.lips.size());
    for (uint8_t l : entry.lips)
        std::printf(" %u", l);
    std::printf("\n");
    audio::Sound sound;
    if (fails(file.decode(index, table, sound)))
        return 1;
    if (!writeFile(argv[5], audio::encodePcmWav(sound))) {
        std::fprintf(stderr, "cannot write %s\n", argv[5]);
        return 1;
    }
    return 0;
}

// Every sound in the files read, and the SoundBytes ones decoded: how many
// of each codec, and any that couldn't be.
int cmdSoundCheck(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mma-check <game folder> <file>...\n");
        return 2;
    }
    SoundBytesTable table;
    if (!openTable(argv[2], table))
        return 1;
    int bad = 0;
    for (int a = 3; a < argc; a++) {
        SoundFile file;
        if (fails(file.open(argv[a])))
            return 1;
        std::map<SoundCodec, size_t> read;
        size_t decoded = 0;
        for (size_t i = 0; i < file.sounds().size(); i++) {
            SoundEntry entry;
            Error e = file.readEntry(i, entry);
            audio::Sound sound;
            if (!e && file.sounds()[i].codec() == SoundCodec::kBytes) {
                e = file.decode(i, table, sound);
                decoded += e ? 0 : 1;
            }
            if (e) {
                std::printf("%s: #%zu %s\n", argv[a], i, e.message.c_str());
                bad++;
                continue;
            }
            read[file.sounds()[i].codec()]++;
        }
        std::printf("%s: %zu EPAC and %zu SoundBytes sounds read, %zu decoded, of %zu\n", argv[a],
                    read[SoundCodec::kEpac], read[SoundCodec::kBytes], decoded, file.sounds().size());
    }
    return bad ? 1 : 0;
}

const Commands kCommands("scoobydoo",
                         {
                             {"mma-sound", "<game folder> <file> <entry> <file.wav>",
                              "a sound from a sounds file, named or numbered, as a WAVE file, and its lips", cmdSound},
                             {"mma-check", "<game folder> <file>...",
                              "whether every sound in the files can be read, and the SoundBytes ones decoded",
                              cmdSoundCheck},
                         });

} // namespace
