// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The shapes the game has its graphics library draw, to the pixel
// (docs/engines/wof/systems/screen.md). For kCLUT8 surfaces; all are
// clipped to them.

#include "common/types.h"
#include "graphics/draw.h"

#include <cstdint>
#include <string_view>

namespace reluva::wof {

/** The game's four colours, by their numbers in its pictures. */
enum Ink : uint8_t { kBlack, kGreen, kRed, kYellow };

/** The step from a space to what follows it; every other character's is 8. */
enum Spacing : int { kNarrowSpaces = 6, kWideSpaces = 8 };

/**
 * A filled oval that looks round on the 4:3 screen: `radius` pixels to
 * each side, and about five sixths of that up and down.
 */
void fillRound(Surface &surface, int x, int y, int radius, Ink ink);

/** Turns the colours of a part over, black for yellow and green for red; the same again turns them back. */
void turnOver(Surface &surface, const Rect &part);

/**
 * Writes in the PC's letters.
 * @param x,y The first one's left column, and the row the capitals stand on.
 */
void write(Surface &surface, int x, int y, std::string_view text, Ink ink, Spacing spacing);

} // namespace reluva::wof
