// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/draw.h"

#include <array>
#include <filesystem>
#include <string>

namespace reluva::director::battlegammon {

constexpr int kPieces = 15; ///< of each player

/** Where the pieces of a pile stand on the stage, the one at the board's edge first. */
using Pile = std::array<Point, kPieces>;

/** Where every piece can stand on one board (docs/engines/director/games/battlegammon/formats/cfg.md). */
struct Places {
    std::array<Pile, 24> points; ///< `Line1` to `Line24`
    /** Black's, then white's. */
    ///@{
    std::array<Pile, 2> home; ///< the pieces borne off
    std::array<Pile, 2> bar;
    ///@}
};

/** Reads a `.cfg`, which has all of its 28 lines. An error is to go after the file's name. */
Error readPlaces(const std::filesystem::path &file, Places &out);

} // namespace reluva::director::battlegammon
