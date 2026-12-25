// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::agi {

/** A logic: one of the game's scripts, its code and the messages the code names. */
struct Logic {
    std::vector<uint8_t> code;
    std::vector<std::string> messages; ///< Message 1 is the first; empty where the script has none of that number.
};

/**
 * Reads a logic resource, unscrambling its messages.
 * @return An error if a part of it runs past its end.
 */
Error parseLogic(std::span<const uint8_t> resource, Logic &out);

} // namespace reluva::agi
