// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A SimAnt install made up for tests: its files by name, with a program of
// our own that starts and ends itself.

#include "tests/support/ne_writer.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace reluva::test {

inline void makeSimant(const std::filesystem::path &dir) {
    TestModule m;
    m.name = "SIMANTW";
    m.flags = 2;
    m.autoData = 2;
    m.heap = 0x200;
    m.stack = 0x400;
    // call far InitTask; mov ax, 4C00h; int 21h
    TestSegment code;
    code.data = {0x9a, 0xff, 0xff, 0, 0, 0xb8, 0, 0x4c, 0xcd, 0x21};
    code.fixups = {{.source = 3, .target = 1, .offset = 1, .first = 1, .second = 91}};
    m.segments = {code, {.data = Bytes(0x40), .flags = 1}};
    m.imports = {"KERNEL"};
    const Bytes program = buildNe(m);

    std::filesystem::create_directories(dir / "SOUND");
    const auto write = [&](const std::string &name, const std::string &data) {
        std::ofstream(dir / name, std::ios::binary) << data;
    };
    write("SIMANTW.EXE", std::string(program.begin(), program.end()));
    for (const char *name : {"MWINNT.DAT", "MWINNT.NDX", "WINGANT.DAT", "WINGANT.NDX", "SHARED.DAT", "SHARED.NDX",
                             "SOUND.DAT", "SOUND.NDX", "SIMANT.CFG", "FONTRES.FON", "FONT1", "FONT2", "FONT3", "FONT4"})
        write(name, "made up");
    for (const char *name : {"ANTTHME1", "ANTTHME2", "ANTTHME3", "ATTACK",   "BADNEWS",  "BLACKQ", "CALL2ARM", "DEFEAT",
                             "GAMETHME", "HAPPY1",   "HAPPY2",   "HMANAWAR", "HMANTHME", "JOLLY1", "JOLLY2",   "JOLLY3",
                             "JOLLY4",   "JOLLY5",   "NEWBODY",  "NEWCOLN2", "OMNIOUS1", "QN4DAY", "REDQ",     "SAD1",
                             "SAD2",     "SAD3",     "SAD4",     "VICTORY",  "VICTQNDD"})
        write(std::string("SOUND/") + name + ".MID", "MThd");
}

} // namespace reluva::test
