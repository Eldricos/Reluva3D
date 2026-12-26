// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's pictures and sprites, and how it draws them
// (docs/engines/noid/formats/pictures.md).

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::noid {

/** The screen, in pixels. */
///@{
constexpr int kScreenW = 320;
constexpr int kScreenH = 200;
///@}

/** The PC's graphics cards that the game draws for here. */
enum class Card {
    kEga, ///< 16 colours, eight pixels to a byte, and two screens to show by turns.
    kCga, ///< Four colours, four pixels to a byte, and one screen.
    /** Black and white. The game draws as for the CGA, in memory, and copies all of that to the card when it's done. */
    kHercules,
};

/** The EGA's 16 colours as it has them unless told otherwise, which this game never does. */
constexpr std::array<Color, 16> kColors = {{{0x00, 0x00, 0x00},
                                            {0x00, 0x00, 0xaa},
                                            {0x00, 0xaa, 0x00},
                                            {0x00, 0xaa, 0xaa},
                                            {0xaa, 0x00, 0x00},
                                            {0xaa, 0x00, 0xaa},
                                            {0xaa, 0x55, 0x00},
                                            {0xaa, 0xaa, 0xaa},
                                            {0x55, 0x55, 0x55},
                                            {0x55, 0x55, 0xff},
                                            {0x55, 0xff, 0x55},
                                            {0x55, 0xff, 0xff},
                                            {0xff, 0x55, 0x55},
                                            {0xff, 0x55, 0xff},
                                            {0xff, 0xff, 0x55},
                                            {0xff, 0xff, 0xff}}};

/**
 * The CGA's four, as it has them in the mode the game chooses (5): on a
 * colour monitor, red where the better-known four have magenta. An EGA in
 * the same mode has magenta all the same.
 */
constexpr std::array<Color, 4> kCgaColors = {
    {{0x00, 0x00, 0x00}, {0x55, 0xff, 0xff}, {0xff, 0x55, 0x55}, {0xff, 0xff, 0xff}}};

/** The Hercules's two; which white it was depended on the monitor. */
constexpr std::array<Color, 2> kHerculesColors = {{{0x00, 0x00, 0x00}, {0xff, 0xff, 0xff}}};

/** The colours a card shows. */
constexpr std::span<const Color> colorsOf(Card card) {
    switch (card) {
    case Card::kEga:
        break;
    case Card::kCga:
        return kCgaColors;
    case Card::kHercules:
        return kHerculesColors;
    }
    return kColors;
}

/** A picture, or the screen: one of its card's colours a pixel, row by row; for the Hercules, one of the CGA's. */
struct Picture {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> pixels;
    Card card = Card::kEga; ///< What it's drawn for. The game draws on a screen as that one's allows.

    /** One of colour 0, `width` by `height`. */
    static Picture blank(int width, int height, Card card = Card::kEga) {
        return {width, height, std::vector<uint8_t>(size_t(width) * size_t(height)), card};
    }
    /** The pixel at (x, y), unchecked. */
    ///@{
    uint8_t &at(int x, int y) { return pixels[size_t(y) * size_t(w) + size_t(x)]; }
    uint8_t at(int x, int y) const { return pixels[size_t(y) * size_t(w) + size_t(x)]; }
    ///@}
};

/** A picture with its mask, which says where it's clear. */
struct Sprite {
    Picture picture;
    std::vector<uint8_t> clear; ///< 1 for each pixel that leaves the screen as it was.
};

/** Reads an unpacked `.XYZ` file: its pictures one after another. */
Error readPictures(std::span<const uint8_t> data, std::vector<Picture> &out);
/** Reads an unpacked `.XXZ` file: each picture followed by its mask. */
Error readSprites(std::span<const uint8_t> data, std::vector<Sprite> &out);

/** Makes an EGA picture one for the CGA, and the Hercules, as the game does with each it reads: a table says which of the four each colour becomes. */
void toCga(Picture &picture);

/**
 * The ways the game draws a picture on the screen, its top left at (x, y):
 * in place of what's there; keeping only the bits of colour both have, for
 * a mask that is a picture too; adding its bits of colour, for the picture
 * that goes with one; and changing those it has, which a second time
 * changes back. As on the game's own screen, x is rounded
 * down to a multiple of 4.
 */
///@{
void copyPicture(Picture &screen, const Picture &picture, int x, int y);
void maskPicture(Picture &screen, const Picture &mask, int x, int y);
void addPicture(Picture &screen, const Picture &picture, int x, int y);
void invertPicture(Picture &screen, const Picture &picture, int x, int y);
///@}
/** The same for a sprite, but where it's clear; partly off a side of the EGA's screen, x is a multiple of 8. */
void drawSprite(Picture &screen, const Sprite &sprite, int x, int y);

/** Every colour's bits set, which is white on any card. */
constexpr uint8_t whiteOf(Card card) {
    return card == Card::kEga ? 15 : 3;
}
/** How many pixels are a byte of the card's screen, or of each of its planes. The game copies no part of one. */
constexpr int cellOf(Card card) {
    return card == Card::kEga ? 8 : 4;
}

/**
 * Copies a part of one screen to another as the game does, whole bytes at a
 * time from the one x is in, and more of them than the width asks for: on
 * the EGA one, and another if x is in the second half of its own; on the
 * CGA one if the width is a multiple of 4, and a row more too.
 */
void copyArea(Picture &screen, const Picture &from, int x, int y, int w, int h);
/** That part of a screen, to be copied back later; what's off the screen is colour 0. x is rounded down to a whole byte. */
Picture cutPicture(const Picture &screen, int x, int y, int w, int h);

} // namespace reluva::noid
