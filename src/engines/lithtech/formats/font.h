// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::lithtech {

/**
 * A font of the game's (.PCF, docs/engines/lithtech/games/mgm2/formats/pcf.md):
 * where each letter is in a picture that has them all in a row.
 */
struct Font {
    /** A letter's place across the picture, in pixels; width 0 if the font hasn't got it. */
    struct Letter {
        uint16_t x = 0;
        uint16_t width = 0;
    };
    std::string picture;             // the PCX's name, in the font's own folder
    std::array<Letter, 256> letters; // by character code
    uint32_t clear = 0;              // the palette index that isn't drawn
    uint32_t space = 0;              // a space's width, in pixels
    uint32_t widest = 0;
    uint32_t height = 0; // the picture's

    /** How wide a text is, its letters side by side; those it hasn't got as a space. */
    int width(std::string_view text) const;
};

/** Reads a font; fails if the file isn't exactly the length they all are. */
Error readFont(const std::vector<uint8_t> &data, Font &out);

/** A value of a course's: a text's without its quotes. */
struct CourseValue {
    std::string name;
    std::string value;
};

/** The values of a course (.DEF, docs/engines/lithtech/games/mgm2/formats/def.md), as they stand in it. */
Error readCourse(const std::vector<uint8_t> &data, std::vector<CourseValue> &out);

} // namespace reluva::lithtech
