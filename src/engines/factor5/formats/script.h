// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::factor5 {

/**
 * A mission's compiled script, a `gvm` file: its parts, and what they're
 * called. Its instructions aren't worked out
 * (docs/engines/factor5/games/rogue/formats/gvm.md).
 */
struct MissionScript {
    struct Symbol {
        std::string name;
        uint32_t offset = 0; // into the program
    };
    std::string name;
    std::vector<Symbol> symbols; // what the game or another script may ask for
    std::vector<uint8_t> program;
};

/** Reads a `gvm` file. */
Error parseMissionScript(std::span<const uint8_t> data, MissionScript &out);

/** The first number of a script, after its file's header. */
constexpr uint32_t kMissionScriptMagic = 0x81f55347;

} // namespace reluva::factor5
