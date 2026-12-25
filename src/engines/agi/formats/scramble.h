// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <span>

namespace reluva::agi {

/** Scrambles or unscrambles text, in place, as the scripts' messages and the object list are: the same does both. */
void scramble(std::span<uint8_t> data);

} // namespace reluva::agi
