// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Wheel of Fortune folder made up for tests: its files by name, with
// contents of our own.

#include <filesystem>
#include <fstream>
#include <string>

namespace reluva::test {

inline void makeWof(const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    const auto write = [&](const char *name, const std::string &data) {
        std::ofstream(dir / name, std::ios::binary) << data;
    };
    write("MENU.EXE", "MZ made up");
    for (const char *name : {"WHEELS.DAT", "VALUES.DAT", "GIRL.DAT", "CHAMPS.DAT"})
        write(name, "made up");
    // Four puzzles of 52 bytes, none used, after 200 bytes that say so.
    std::string puzzles(200 + 4 * 52, '\0');
    puzzles[0] = 4;
    write("ANSWERS.DAT", puzzles);
}

} // namespace reluva::test
