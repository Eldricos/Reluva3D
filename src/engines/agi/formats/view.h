// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::agi {

/** One drawing of a view. */
struct Cel {
    int width = 0; ///< In a picture's pixels, each two of the screen's wide.
    int height = 0;
    uint8_t transparent = 0;     ///< The colour that isn't drawn.
    bool mirrored = false;       ///< It's another loop's cel, turned round.
    std::vector<uint8_t> pixels; ///< A colour each, 0-15, by rows from the top, as this loop shows them.
};

/** Drawings shown one after another: a figure walking one way, say. */
struct Loop {
    std::vector<Cel> cels;
};

/** A view resource: a figure or a thing, in all its drawings. */
struct View {
    std::vector<Loop> loops;
    std::string description; ///< What the inventory says of it; empty where it has none.
    size_t size = 0;         ///< Bytes read, to the end of the last part.
};

/**
 * Reads a view resource.
 * @return An error if a part of it is past its end, or a row is wider than its cel.
 */
Error parseView(std::span<const uint8_t> resource, View &out);

} // namespace reluva::agi
