// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/draw.h"

#include <random>
#include <vector>

namespace reluva::paganitzu {

/**
 * The ways a picture comes onto the title's and the story's screens, as the
 * original's picture library has them
 * (docs/engines/paganitzu/systems/title.md#how-pictures-appear).
 */
enum class Reveal {
    kFromRight, ///< Slides in from that edge of its place.
    kSpiral,    ///< In squares, round and round from the middle.
    kScattered, ///< In squares, in no order.
};

/** A piece of a picture, and where in the picture's place it's drawn. */
struct RevealPiece {
    Rect part;
    Point at;
};

/**
 * What to draw one after another for a picture of that size to appear. The
 * last leaves it whole.
 * @param grain The squares' side, or how much further each piece slides.
 * @param random For kScattered only.
 */
std::vector<RevealPiece> revealPieces(Reveal way, int width, int height, int grain, std::mt19937 &random);

} // namespace reluva::paganitzu
