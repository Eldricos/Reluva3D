// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/view.h"

#include <optional>
#include <vector>

namespace reluva::jedi {

/** A place on the level's plan, as the camera has it. */
template<typename Number>
struct PlanPointOf {
    Number x = 0;
    Number z = 0;
};
using PlanPoint = PlanPointOf<Fixed>;

/** A stretch of the screen's columns, and what is seen of a wall there. */
template<typename Number>
struct WallPieceOf {
    int wall = 0; // in its sector
    /** The columns it's drawn in. */
    ///@{
    int left = 0;
    int right = 0;
    ///@}
    /** All the columns it would take up, which slopes are measured over. */
    ///@{
    int fullLeft = 0;
    int fullRight = 0;
    ///@}
    PlanPointOf<Number> start; // the full piece's left end
    Number endZ = 0;           // its right end's
    Number u = 0;              // where on the texture the left end is
    /** Whether z changes the more along it, not x: what each column is worked out from. */
    bool alongZ = false;
    Number slope = 0;  // of the other for 1 of that one
    Number uSlope = 0; // of the texture for 1 of that one
    /** The whole wall's ends, not cut to the view. */
    ///@{
    PlanPointOf<Number> from;
    PlanPointOf<Number> to;
    ///@}
};
using WallPiece = WallPieceOf<Fixed>;

/**
 * What is in view of a wall seen from its front, or nothing (0x51f30).
 * @param from,to Its ends, the left one first.
 * @param length How many of its texture's pixels it is long.
 */
template<typename Number>
std::optional<WallPieceOf<Number>> fitWall(const ViewOf<Number> &view, PlanPointOf<Number> from, PlanPointOf<Number> to,
                                           Number length);

/** What a sector is drawn through. */
template<typename Number>
struct OpeningOf {
    int left = 0;
    int right = kScreenWidth - 1;
    Number depth = 0; // of its nearer end: what is before it isn't drawn
};
using Opening = OpeningOf<Fixed>;

/**
 * What each column shows of a sector's walls, from left to right, where
 * some hide others (0x5260c).
 * @param limit How many pieces there's room for.
 */
template<typename Number>
std::vector<WallPieceOf<Number>> visiblePieces(const std::vector<WallPieceOf<Number>> &walls,
                                               const OpeningOf<Number> &opening, size_t limit);

} // namespace reluva::jedi
