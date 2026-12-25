// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** A picture in the palette's colours, in the order the game draws from: by columns, each from the bottom up. */
struct Picture {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> pixels;

    /** The colour at (x, y), y down from the top; not checked against the size. */
    uint8_t at(int x, int y) const { return pixels[size_t(x) * size_t(h) + size_t(h - 1 - y)]; }
};

/** How a picture's columns are packed, by its header's number. */
enum class Packing {
    kNone = 0,
    kRuns = 1,       // runs of a colour
    kSeeThrough = 2, // runs of see-through pixels, which come out as colour 0
};

/**
 * Unpacks a picture's columns into `out`, sized already.
 * @param base Where the columns' offsets count from.
 * @param table Where those offsets are, one for each column.
 */
Error unpackColumns(const std::vector<uint8_t> &data, size_t base, size_t table, Packing packing, Picture &out);

/** A texture, or a part of the status bar or a weapon (.bm; docs/engines/jedi/games/darkforces/formats/bm.md). */
struct Bitmap {
    /** Colour 0 is see-through. */
    static constexpr int kSeeThrough = 8;

    struct Part {
        Picture picture;
        int flags = 0;

        bool seeThrough() const { return (flags & kSeeThrough) != 0; }
    };

    /** One for most files; several for a switch or an animated texture. */
    std::vector<Part> parts;
    /** How many parts a second an animated texture shows; 0 for a switch, whose parts are its states. */
    int rate = 0;
};

Error parseBitmap(const std::vector<uint8_t> &data, Bitmap &out);

} // namespace reluva::jedi
