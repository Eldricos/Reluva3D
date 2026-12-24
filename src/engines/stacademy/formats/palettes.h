// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::stacademy {

/**
 * Reads a palette's colours (`.PAL`; docs/engines/stacademy/formats/palettes.md),
 * made 8-bit; the tables after them, for lighting and blending, are left.
 */
Error readPalette(const uint8_t *data, size_t size, std::array<Color, 256> &out);

} // namespace reluva::stacademy
