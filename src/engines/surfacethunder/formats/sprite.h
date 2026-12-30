// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::surfacethunder {

/**
 * A `.mgs` sprite, or a font's glyphs: frames of one size, each a byte a
 * pixel into a palette of its own, with an alpha a pixel in most
 * (docs/engines/surfacethunder/formats/mgs.md).
 */
struct Sprite {
    int w = 0;
    int h = 0;
    uint32_t flags = 0; ///< as stored: 0x2209 with alpha, 0x2201 without
    /** One frame: w * h each, pixels outside its spans 0 and transparent. */
    struct Frame {
        std::vector<uint8_t> index;
        std::vector<uint8_t> alpha; ///< 255 opaque; where it has none, 0 for index 0, else 255
    };
    std::vector<Frame> frames;
    std::array<Color, 256> palette{}; ///< the entries the file doesn't give are black
};

/** Reads a `.mgs` sprite; fails if the mark is missing or a frame runs past its end. */
Error parseSprite(const std::vector<uint8_t> &bytes, Sprite &out);

/** A `.mgFont` font: a glyph for each character from `first` to `last`, in a sprite. */
struct Font {
    uint16_t first = 0;
    uint16_t last = 0;
    uint16_t height = 0; ///< as stored; the sprite's frames are taller in most
    /** How far a glyph moves the pen, and how far right of the pen it's drawn (0x44133c). */
    struct Glyph {
        int16_t advance = 0;
        int16_t offset = 0;
    };
    std::vector<Glyph> glyphs; ///< from `first`, each one's frame the same in `sprite`
    Sprite sprite;
};

/**
 * Reads a `.mgFont` font; fails if the mark is missing, it's in the older
 * layout three fonts have (which the program doesn't name), or it's damaged.
 */
Error parseFont(const std::vector<uint8_t> &bytes, Font &out);

/** A frame as RGBA, by the sprite's palette and alpha. */
image::Image spriteFrameToImage(const Sprite &sprite, size_t frame);

} // namespace reluva::surfacethunder
