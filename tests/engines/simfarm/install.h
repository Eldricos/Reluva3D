// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// SimFarm made up for tests: its files by name, each as little as Verify
// Game Files takes for whole, in a folder or for a disc.

#include "tests/support/iso_writer.h"
#include "tests/support/ne_writer.h"
#include "tests/support/zip_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::test {

/** The files of an install, their names as the CD has them, under `folder` ("" or "SIMFARM/"). */
inline std::vector<IsoEntry> simfarmFiles(const std::string &folder = {}) {
    TestModule program;
    program.name = "WSIMFARM";
    program.flags = 2;
    program.autoData = 2;
    program.heap = 0x200;
    program.stack = 0x400;
    // It starts and ends: call far InitTask; mov ax, 4C00h; int 21h
    TestSegment code;
    code.data = {0x9a, 0xff, 0xff, 0, 0, 0xb8, 0, 0x4c, 0xcd, 0x21};
    code.fixups = {{.source = 3, .target = 1, .offset = 1, .first = 1, .second = 91}};
    program.segments = {code, {.data = Bytes(0x40), .flags = 1}};
    program.imports = {"KERNEL"};

    const std::vector<uint8_t> archive(30, 7);
    // One file, then the entry that says where the archive ends.
    std::vector<uint8_t> index(40);
    index[0] = index[20] = 'a';
    index[36] = uint8_t(archive.size());

    // The format: PCM, mono, 11025 Hz, 8 bits; then 2 bytes of sound.
    const std::vector<uint8_t> effect = {
        'R', 'I',  'F',  'F', 38, 0,    0,    0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16,  0, 0, 0, 1, 0,    1,
        0,   0x11, 0x2b, 0,   0,  0x11, 0x2b, 0, 0,   1,   0,   8,   0,   'd', 'a', 't', 'a', 2, 0, 0, 0, 0x80, 0x90};
    // One track of one note.
    const std::vector<uint8_t> song = {'M', 'T',  'h',  'd',  0,   0,    0, 6,    0,    0,  0, 1,
                                       0,   96,   'M',  'T',  'r', 'k',  0, 0,    0,    12, 0, 0x90,
                                       60,  0x40, 0x60, 0x80, 60,  0x40, 0, 0xff, 0x2f, 0};

    std::vector<IsoEntry> files = {{"WSIMFARM.EXE", buildNe(program)},
                                   {"MEGADATA.EEA", archive},
                                   {"MEGADATA.IDX", index},
                                   {"SCHEDUAL.HIS", {0}},
                                   {"WSIMFARM.HLP", {0}},
                                   {"README.WRI", {0}}};
    for (char scenario = '0'; scenario < '8'; ++scenario)
        files.push_back({std::string("SCEN") + scenario + ".SSM", {1}});
    for (const char *name : {"ALMONDS",  "APPLES",   "BARLEY", "CARROTS",  "CORN",    "COTTON",   "GLADIOLU", "GRAPES",
                             "LETTUCE",  "OATS",     "ONIONS", "ORANGES",  "PEANUTS", "POTATOES", "RICE",     "SORGHUM",
                             "SOYBEANS", "STRAWBER", "SUGAR",  "SUNFLOWE", "SWEET",   "TOBACCO",  "TOMATOES", "WHEAT"})
        files.push_back({std::string("CROPS/") + name + ".CRP", std::vector<uint8_t>(5890)});
    for (const char *name :
         {"BIRD1",    "BIRD2",  "BOOS",   "BULLDOZE", "CHEERS",   "CLICK",    "COMPBEEP", "COW1",    "COW2",
          "EXPLODE2", "FLOOD2", "HORSE1", "PIG",      "PLANE",    "PLOPITEM", "PLOPTOOL", "ROOSTER", "SHEEP1",
          "SHEEP2",   "SMACK",  "SWARM",  "THUNDER",  "TORNADO2", "UHOH",     "WIND"})
        files.push_back({std::string("SOUND/") + name + ".WAV", effect});
    for (const char *name : {"ALIEN", "AMAIN", "CARNIVAL", "COWMAN", "DFARM", "FFARM", "GENFARM", "RODEO"})
        files.push_back({std::string("SOUND/") + name + ".MID", song});
    for (IsoEntry &file : files)
        file.path = folder + file.path;
    return files;
}

/** What the CD has in the game's folder that an install doesn't need, and beside it. */
inline std::vector<IsoEntry> simfarmCdExtras() {
    return {{"MAXIS.EXE", {1}},
            {"SIMFARM/SIMFARM.MVB", {1}},
            {"SIMFARM/INFO.EXE", {1}},
            {"SIMFARM/SETUP/VERMONT1.HLP", {1}},
            {"SIMFARM/EREG/EREG.EXE", {1}}};
}

inline void writeFiles(const std::filesystem::path &dir, const std::vector<IsoEntry> &files) {
    for (const IsoEntry &file : files)
        writeFile(dir / file.path, file.data);
}

} // namespace reluva::test
