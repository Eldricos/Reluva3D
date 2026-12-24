// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>

namespace reluva {

/** WinG's kinds of dither, in its reference's order (docs/common/graphics/halftone.md). */
enum class HalftoneDither : uint8_t { kDispersed4x4, kDispersed8x8, kClustered4x4 };

/**
 * 256 colours to dither every other with, 0x00bbggrr: six steps of red,
 * green and blue, a ramp of greys, and Windows' 20 in their own slots.
 * Slots i and 255 - i are each other's opposites, but for Windows' own.
 */
const std::array<uint32_t, 256> &halftonePalette();

/** The slot of a colour of that palette's six steps, each of 0 to 5. */
uint8_t halftoneSlot(int red, int green, int blue);

/** 8 rows of 8 slots of that palette that look like a colour (0x00bbggrr) from afar. */
std::array<uint8_t, 64> halftonePattern(uint32_t color, HalftoneDither dither);

} // namespace reluva
