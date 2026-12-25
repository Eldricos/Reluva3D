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

/** A picture, or the screen: a colour (0-15) a pixel, row by row. */
struct Picture {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> pixels;

    /** One of colour 0, `width` by `height`. */
    static Picture blank(int width, int height) {
        return {width, height, std::vector<uint8_t>(size_t(width) * size_t(height))};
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
/** The same for a sprite, but where it's clear; partly off a side of the screen, x is a multiple of 8. */
void drawSprite(Picture &screen, const Sprite &sprite, int x, int y);

/**
 * Copies a part of one screen to another as the game does, eight pixels at
 * a time: from the eight x is in, one eight more than the width asks for,
 * and another if x is in the second half of its own.
 */
void copyArea(Picture &screen, const Picture &from, int x, int y, int w, int h);
/** That part of a screen, to be copied back later; what's off the screen is colour 0. x is rounded down to a multiple of 8. */
Picture cutPicture(const Picture &screen, int x, int y, int w, int h);

} // namespace reluva::noid
