// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Family Feud folder made up for tests: its files by name, holding
// nothing of the game's.

#include <filesystem>
#include <fstream>
#include <string>

namespace reluva::test {

/** Makes the folder; `played` adds the two files the game writes in play. */
inline void makeFamilyFeud(const std::filesystem::path &dir, bool played = false) {
    std::filesystem::create_directories(dir);
    const auto write = [&](const std::string &name, const std::string &data) {
        std::ofstream(dir / name, std::ios::binary) << data;
    };
    write("menu.exe", "MZ made up");
    for (const char *name : {"ban.cut", "board.cut", "brof.cut", "champ.cut", "dadf.cut", "f1.cut", "f2.cut",
                             "logo.cut", "momf.cut", "monox.cut", "sisf.cut", "micprint.esi", "mono.esi"})
        write(name, "made up");
    for (int i = 1; i <= 46; ++i)
        write("qs" + std::to_string(i) + ".ff", "made up");
    for (int i = 1; i <= 30; ++i)
        write("fq" + std::to_string(i) + ".ff", "made up");
    if (played) {
        write("champs.lst", "SMITH\r\n10000 ");
        write("flags.ff", "1 0 0 0 ");
    }
}

} // namespace reluva::test
