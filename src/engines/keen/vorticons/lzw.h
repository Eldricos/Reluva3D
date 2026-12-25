// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// How episode 1's graphics files are packed. See
// docs/engines/keen/formats/vorticons-graphics.md.

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::keen::vorticons {

/** Unpacks a whole file, which starts with its unpacked size and its codes' greatest length. */
Error unpackLzw(std::span<const uint8_t> file, std::vector<uint8_t> &out);

} // namespace reluva::keen::vorticons
