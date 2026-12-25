// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A Clue: Master Detective install made up for tests: its files by name, as
// long as the game needs them, with nothing of the game's in them.

#include "tests/support/zip_writer.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

inline void makeCluemd(const std::filesystem::path &dir) {
    // A DOS header saying three pages, the last of 100 bytes.
    std::vector<uint8_t> program(2 * 512 + 100);
    program[0] = 'M';
    program[1] = 'Z';
    program[2] = 100;
    program[4] = 3;
    for (const char *name : {"CLUE.EXE", "EGACLUE.EXE", "CGACLUE.EXE", "TDYCLUE.EXE"})
        writeFile(dir / name, program);
    for (const auto &[name, size] : std::vector<std::pair<std::string, size_t>>{{"TITLE.EGA", 14000},
                                                                                {"ALIVE.EGA", 18000},
                                                                                {"DEAD.EGA", 18000},
                                                                                {"BOARD.EGA", 20000},
                                                                                {"CARDS.EGA", 34720},
                                                                                {"SPRITES.EGA", 46592},
                                                                                {"CHARSET", 1016}})
        writeFile(dir / name, std::vector<uint8_t>(size, 0x55));
}

} // namespace reluva::test
