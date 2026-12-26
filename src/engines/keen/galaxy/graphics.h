// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 4 and 5's pictures, sprites, tiles and fonts, and what else is
// in EGAGRAPH. See docs/engines/keen/formats/galaxy-graphics.md.

#include "common/types.h"
#include "engines/keen/galaxy/program.h"
#include "engines/keen/picture.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::keen::galaxy {

/** A picture of something that moves. Its places are in the games' own unit, a 16th of a pixel. */
struct Sprite {
    Picture picture;
    // From the thing's place to the picture's top left.
    int originX = 0;
    int originY = 0;
    // The part of it that touches things, from the thing's place.
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
    int shifts = 1; ///< To how many places within 8 pixels the game draws it: 1, 2 or 4.
};

/** Letters of one height. */
struct Font {
    /** A letter: a byte for each pixel, 1 where it's drawn. None for a character it hasn't got. */
    struct Glyph {
        int width = 0;
        std::vector<uint8_t> pixels;
    };
    int height = 0;
    std::array<Glyph, 256> glyphs;

    /** How wide some text is. */
    int measure(std::span<const uint8_t> text) const;
};

/** A chunk after the tiles, unpacked. */
struct Extra {
    size_t chunk = 0;
    ExtraKind kind = ExtraKind::kText;
    std::vector<uint8_t> bytes;
};

/** All that's in the file. */
struct Graphics {
    static constexpr size_t kFirstFont = 3; ///< The first font's chunk.
    static constexpr size_t kFonts = 3;
    static constexpr size_t kFirstPicture = kFirstFont + kFonts;

    std::vector<Font> fonts;
    std::vector<Picture> pictures; ///< From chunk kFirstPicture on, then the masked ones.
    size_t maskedPictures = 0;     ///< How many of them are.
    std::vector<Sprite> sprites;
    std::vector<Picture> glyphs;       ///< 8x8: parts of windows and of the score box.
    std::vector<Picture> maskedGlyphs; ///< 8x8.
    std::vector<Picture> tiles;        ///< The back layer's, 16x16; one without pixels isn't in the file.
    std::vector<Picture> maskedTiles;  ///< The front layer's.
    std::vector<Extra> extras;
};

/** Reads the file, and checks that every chunk ends where the next begins. */
Error readGraphics(std::span<const uint8_t> file, const Program &program, Graphics &out);

/** The giant letters of the openings: one picture, black and white. */
Error readLetters(std::span<const uint8_t> chunk, Picture &out);

/**
 * One of the stars of episode 5's exploding galaxy: its place on the
 * screen, and how far it goes at each step, in 128ths of a pixel.
 */
struct Star {
    uint16_t x = 0;
    uint16_t y = 0;
    int16_t speedX = 0;
    int16_t speedY = 0;
};
/** Reads them, all 4000. */
Error readStars(std::span<const uint8_t> chunk, std::vector<Star> &out);

/** A recording of keys that the game plays by itself. */
struct Demo {
    /** Keys, and how many of the game's steps they're held for. */
    struct Keys {
        uint8_t steps = 0;
        /** Up, neither or down (0 to 2) in bits 0 and 1, left to right in 2 and 3, jump in 4, pogo in 5. */
        uint8_t held = 0;
    };
    /** How many the original has room for as it records (0x15339). */
    static constexpr size_t kMost = 0x1000 / 2 - 1;

    /** Goes on with a step in which so much is held. */
    void add(uint8_t held);

    int level = 0;
    std::vector<Keys> keys;
};
/** Reads one; the chunk may go on after it. */
Error readDemo(std::span<const uint8_t> chunk, Demo &out);
/** One as readDemo() reads it, and as the original writes it to a file of its own. */
std::vector<uint8_t> packDemo(const Demo &demo);

} // namespace reluva::keen::galaxy
