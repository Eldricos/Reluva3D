// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// An area's map: its picture, and where a place in the area falls on it,
// by the ARE's Map struct (docs/engines/odyssey/games/kotor/systems/interface.md).

#include <array>
#include <optional>

namespace reluva::odyssey {

class GFFStruct;

/** How an area's world points fall on its map, by the ARE's Map struct. */
struct AreaMap {
    /** The map's size in its pixels, which are its picture's from the top left, by 0x509abb and 0x578aa9. */
    static constexpr int kWidth = 440;
    static constexpr int kHeight = 256;

    int northAxis = 0;  ///< 0 to 3: which way of the area's is the map's up
    int zoom = 1;       ///< MapZoom
    int resolution = 0; ///< MapResX: the explored grid's columns
    std::array<float, 2> world1{};
    std::array<float, 2> world2{};
    std::array<int, 2> map1{}; ///< In the map's pixels
    std::array<int, 2> map2{};

    /**
     * Reads the ARE's Map struct, its MapPt fields as fractions of the map
     * when they're floats and as pixels when they're integers, as
     * 0x509a91 does; false if it has none, or its points don't span it.
     */
    bool read(const GFFStruct &are);

    /** Where a world point falls on the map, in its pixels, unrounded. */
    std::array<float, 2> place(float x, float y) const;

    /** Where a world point falls, rounded as 0x578a10 rounds it; none if off the map. */
    std::optional<std::array<int, 2>> pixel(float x, float y) const;

private:
    std::array<float, 2> turned(float x, float y) const;

    float _scaleX = 1; // world units a map pixel, along the turned axes
    float _scaleY = 1;
    float _offsetX = 0;
    float _offsetY = 0;
};

} // namespace reluva::odyssey
