// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::gamepp {

constexpr int32_t kNoKey = -1;

/**
 * Reads keyboard.txt: which key does each of the game's actions, by the
 * action's number, as Windows numbers keys; kNoKey for none.
 */
std::vector<int32_t> readKeyboard(std::span<const uint8_t> data);

} // namespace reluva::gamepp
