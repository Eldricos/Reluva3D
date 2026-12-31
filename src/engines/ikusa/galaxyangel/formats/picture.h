// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <string>
#include <vector>

// Galaxy Angel's pictures and animations
// (docs/engines/ikusa/games/galaxyangel/formats/pictures.md).

namespace reluva::ikusa::galaxyangel {

/** A picture, still or of several frames, and where it goes on the 640 by 480 screen. */
struct Picture {
    /** A frame and how long it's shown. */
    struct Step {
        uint32_t frame = 0;
        uint32_t milliseconds = 0;
    };
    std::string kind; ///< its file's first letters: "T32", "TBM", "4444", "1555", "TAN" or "PRM"
    uint32_t flags = 0;
    uint32_t id = 0; ///< the screen's own number for it
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    std::vector<image::Image> frames; ///< one, but for a TAN
    std::vector<Step> steps;          ///< a TAN's, gone through over and over; empty for the others
};

/** Whether `data` starts as one of those does. */
bool isPicture(const std::vector<uint8_t> &data);
/** Decodes one whole. A PRM, a plain shape, comes as its rectangle filled. */
Error readPicture(const std::vector<uint8_t> &data, Picture &out);

/** An animation (RAT): objects, each a picture, moved from key to key. */
struct Animation {
    /** How an object is at a frame; between two keys it changes evenly. */
    struct Key {
        uint32_t frame = 0;
        uint32_t colour = 0; ///< its pixels are multiplied by it: ARGB
        int turn[3] = {};    ///< about x, y and z, in degrees
        int stretch[2] = {}; ///< across and down, in per cent
        int event = -1;      ///< a number the program is told on reaching it; -1 for none
        int x = 0;
        int y = 0;
    };
    struct Object {
        std::string file; ///< its picture, in the same archive
        int leader = -1;  ///< the object it moves with; -1 for none
        int copyOf = -1;  ///< the object whose picture it shares; -1 for none
        uint32_t flags = 0;
        int part = -1; ///< not worked out; -1 in most
        int centreX = 0;
        int centreY = 0;
        std::vector<Key> keys;

        /** Whether it goes round and round, whatever the rest does. */
        bool loops() const { return (flags & 8) != 0; }
    };
    uint32_t framesPerSecond = 0;
    uint32_t length = 0; ///< in frames
    uint32_t hold = 0;   ///< the frame it stops at once it's in, until it's told to go
    uint32_t last = 0;
    uint32_t id = 0;
    std::vector<Object> objects;
};

/** Reads an animation whole. */
Error readAnimation(const std::vector<uint8_t> &data, Animation &out);

} // namespace reluva::ikusa::galaxyangel
