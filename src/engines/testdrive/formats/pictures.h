// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Picture files (*.PES): docs/engines/testdrive/formats/pes.md.

#include "common/types.h"
#include "graphics/draw.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::testdrive {

/** One of a file's pictures. */
struct Shape {
    std::string name; ///< Four letters at most.
    int width = 0;    ///< In pixels, a multiple of 8.
    int height = 0;
    Point hotSpot; ///< What of it goes where it's drawn at, for one that moves.
    Point place;   ///< Where it goes on the screen, for one that doesn't.
    /**
     * Colours 0 to 15, row by row from the top. In an outline, which keeps
     * what's behind it where its bits are 1, 15 is see-through.
     */
    std::vector<uint8_t> pixels;
};

/** Reads a file's shapes; fails if it's damaged, by its checksum too. */
Error readPictures(std::span<const uint8_t> file, std::vector<Shape> &out);

/** The first shape with that name, or null. */
const Shape *findShape(const std::vector<Shape> &shapes, std::string_view name);

} // namespace reluva::testdrive
