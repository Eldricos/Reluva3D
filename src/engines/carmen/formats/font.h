// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::carmen {

/** The game's lettering, which is in its program (docs/engines/carmen/formats/program.md). */
struct Font {
    /** A character, drawn from the top of its line. */
    struct Character {
        int width = 0;
        int height = 0; // 0 for a space
        std::vector<uint8_t> rows;

        /** Whether the pixel is part of the letter, for `x` and `y` within its size. */
        bool pixel(int x, int y) const { return rows[size_t(y) * rowBytes() + size_t(x) / 8] >> (7 - x % 8) & 1; }
        size_t rowBytes() const { return (size_t(width) + 7) / 8; }
    };

    int ascent = 0;  // rows above the line letters stand on
    int descent = 0; // rows below it that lines are set apart for; tails can go lower
    int lineGap = 0; // between two lines
    int spacing = 0; // after each character
    uint8_t first = 0;
    std::vector<Character> characters; // from `first` on

    /** The character with a code, or null: the game leaves out those it doesn't have. */
    const Character *find(uint8_t code) const {
        return code >= first && size_t(code - first) < characters.size() ? &characters[size_t(code - first)] : nullptr;
    }
};

/** Reads the font at the start of `data`, which can go on past its end. */
Error readFont(std::span<const uint8_t> data, Font &out);

} // namespace reluva::carmen
