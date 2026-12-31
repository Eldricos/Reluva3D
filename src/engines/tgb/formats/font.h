// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <string>
#include <vector>

// A font's letters, already drawn (.uft)
// (docs/engines/tgb/games/majestymanor/formats/uft.md).

namespace reluva::tgb {

/** A font at one size, with the letters that were drawn for it: not every one there is. */
struct Font {
    /** A letter: where it is in a picture, and where it's drawn from the pen. */
    struct Letter {
        int picture = 0;
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        int across = 0; ///< From the pen to its left side.
        int up = 0;     ///< From the letters' foot to its top.
        int advance = 0;
    };

    std::string name;
    int size = 0;
    int lineHeight = 0;
    int foot = 0; ///< From a line's top to the letters' foot.
    int depth = 0;
    std::vector<Letter> letters;
    std::vector<image::Image> pictures; ///< In grey: how much of each pixel a letter covers.
    uint32_t firstCharacter = 0;
    std::vector<int32_t> map; ///< The letter of each character from the first; -1 for none.

    /** Reads a file; fails, with nothing kept, if it isn't one or is damaged. */
    Error read(const std::vector<uint8_t> &file);
    /** A character's letter, or nullptr if the font hasn't got it. */
    const Letter *letter(uint32_t character) const;
    /** Takes from another the letters that this one hasn't got. */
    void addMissing(const Font &other);

private:
    Error readParts(const std::vector<uint8_t> &file);
};

} // namespace reluva::tgb
