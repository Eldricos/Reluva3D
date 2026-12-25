// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace reluva::carmen {

/** The colours of a picture, as VGA shows them. */
constexpr int kColors = 16;
using Colors = std::array<Color, kColors>;

/** A colour's red, green or blue on VGA goes from 0 to this. */
constexpr int kBrightest = 63;
/** A colour as VGA shows it. */
constexpr Color vgaColor(int red, int green, int blue) {
    // The high bits again below, so that the brightest is the brightest here too.
    const auto wide = [](int level) { return uint8_t(level << 2 | level >> 4); };
    return {wide(red), wide(green), wide(blue)};
}

/** How many bytes a palette is, with its colours for every display. */
constexpr size_t kPaletteSize = 99;

/** A picture, unpacked (docs/engines/carmen/formats/pictures.md). */
struct Picture {
    int width = 0;
    int height = 0;
    int bits = 0;                // a pixel's as stored: 4, or 1 for a shape
    int packing = 0;             // 0 to 4
    std::vector<uint8_t> pixels; // a byte each, rows from the top: a colour's number, or in a shape 0 or 1

    uint8_t pixel(int x, int y) const { return pixels[size_t(y) * size_t(width) + size_t(x)]; }
};

/** What a set of pictures says of those that follow it. */
struct PictureSet {
    int count = 0;
    std::optional<Colors> colors; // none if they're the program's own
};

/** Each reads a whole resource, and fails if anything is left over. */
///@{
Error readPicture(std::span<const uint8_t> data, Picture &out);
Error readPictureSet(std::span<const uint8_t> data, PictureSet &out);
/** Palettes one after another. */
Error readPalettes(std::span<const uint8_t> data, std::vector<Colors> &out);
///@}

/** Reads the palette at the start of `data`, which can go on past its end. */
Error readPalette(std::span<const uint8_t> data, Colors &out);

/**
 * The picture in its colours, a shape in white.
 * @param seeThrough Leaves out colour 0, as the game does where it draws a
 *     picture over something: that's its choice each time, and nothing in
 *     the picture says so.
 */
image::Image toImage(const Picture &picture, const Colors &colors, bool seeThrough);

} // namespace reluva::carmen
