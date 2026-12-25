// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/agi/formats/picture.h"
#include "engines/agi/formats/view.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::agi {

/**
 * Priorities below this don't say what is in front of what. They mark lines
 * and places on the ground: where figures can't go, or that tell a script
 * when one is there.
 */
constexpr uint8_t kFirstDepth = 3;

/**
 * What a picture is drawn on, and figures over it: a colour and a priority
 * for each pixel. A thing of a higher priority is in front.
 */
class Canvas {
public:
    /** Blank, as clear() leaves it. */
    Canvas();

    /** Makes it as a picture starts: white, all of the lowest depth figures have. */
    void clear();
    /** Draws a picture's steps over what's there. */
    void draw(const Picture &picture);

    /** The pixel at (x, y): its colour, and its priority, each 0-15; not checked against the size. */
    ///@{
    uint8_t colour(int x, int y) const { return _pixels[at(x, y)] & 0xf; }
    uint8_t priority(int x, int y) const { return _pixels[at(x, y)] >> 4; }
    ///@}

    /**
     * Draws a cel where nothing of a higher priority is.
     * @param x Its left edge.
     * @param y Its lowest row.
     * @return Whether any of it could be seen.
     */
    bool drawCel(const Cel &cel, int x, int y, uint8_t priority);
    /**
     * Makes a cel a part of the picture, as `add.to.pic` does.
     * @param priority 0 for the depth of the row its feet are in.
     * @param margin Under 4, a priority put round its feet, to keep figures off it; else none is.
     */
    void addToPicture(const Cel &cel, int x, int y, uint8_t priority, uint8_t margin);

    /** The priority a figure has by how far down the picture its feet are. */
    static uint8_t depthOfRow(int y);

private:
    friend class PictureArtist;

    static size_t at(int x, int y) { return size_t(y) * kPictureWidth + size_t(x); }
    /** Nothing off the canvas. */
    void setPriority(int x, int y, uint8_t priority);
    /** The priority a figure is compared with at a pixel, one of the ground's marks passed over for what's below it. */
    uint8_t depthAt(int x, int y) const;

    /**
     * A byte for each pixel, by rows from the top: the colour in bits 0-3,
     * the priority in bits 4-7, as the original has them.
     */
    std::vector<uint8_t> _pixels;
};

} // namespace reluva::agi
