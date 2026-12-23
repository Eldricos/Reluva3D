// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <vector>

namespace reluva::ishell {

/**
 * A shape within an element, as a document gives one: where it can be
 * clicked, and what of it is drawn. In pixels from the element's corner.
 */
class Region {
public:
    /** Reads a document's numbers for one; false if they aren't a region's. */
    bool parse(const std::vector<uint32_t> &data);
    /** Whether the pixel is within it. */
    bool contains(int x, int y) const;

private:
    int _left = 0;
    int _top = 0;
    int _width = 0;
    int _height = 0;
    std::vector<uint8_t> _mask; // a byte a pixel of its bounds, 1 within it; empty for a plain rectangle
};

} // namespace reluva::ishell
