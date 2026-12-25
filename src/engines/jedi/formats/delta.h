// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::jedi {

/** Where a Delta is drawn, other than in its own place. */
struct DeltaPlacement {
    int x = 0; // moved so much
    int y = 0;
    std::optional<int> mirror; // turned left to right before: column c goes to this less c
};

/**
 * A picture placed on a 320 by 200 screen, kept as the pieces of rows it
 * is drawn in (DELT; docs/engines/jedi/games/darkforces/formats/delt.md). What no piece covers is see-through.
 */
struct Delta {
    /** Pixels in a row from (x, y) on the screen. */
    struct Run {
        int x = 0;
        int y = 0;
        size_t first = 0; // in Delta::pixels
        size_t count = 0;
    };

    /** The area it says it covers, corners included; may be larger than what it draws. */
    ///@{
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
    ///@}
    std::vector<Run> runs;
    std::vector<uint8_t> pixels; // the palette's colours

    /** Draws it over `w` by `h` pixels of 8 bits, clipped to them. */
    void draw(std::vector<uint8_t> &screen, int w, int h, const DeltaPlacement &at = {}) const;
};

Error parseDelta(const std::vector<uint8_t> &data, Delta &out);

/**
 * Several, for an animation's frames or a menu's parts (ANIM;
 * docs/engines/jedi/games/darkforces/formats/anim.md).
 */
Error parseAnimation(const std::vector<uint8_t> &data, std::vector<Delta> &out);

} // namespace reluva::jedi
