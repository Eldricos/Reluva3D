// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reluva::director {

/** How a field's text looks from one character up to the next style's first. */
struct TextStyle {
    size_t first = 0;
    int font = 0; ///< by its number in the movie's list
    int size = 0;
    int lineHeight = 0;
    int ascent = 0;
    bool bold = false;
    bool italic = false;
    bool underlined = false;
    Color color;
};

/** A field member (docs/engines/director/formats/cast-members.md#fields). */
struct Field {
    std::string text; ///< in Windows' characters
    std::vector<TextStyle> styles;
    int height = 0; ///< of its box, which cuts the text off; 0 for one as high as its text
};

/** A field from its `STXT`. */
Error readField(std::span<const uint8_t> data, Field &out);

/** The height of a field's box, from the member's own part; 0 for one as high as its text. */
Error readFieldHeight(std::span<const uint8_t> details, int &out);

/** The names of a movie's fonts by their numbers, from its `Fmap`. */
Error readFonts(std::span<const uint8_t> data, std::map<int, std::string> &out);

} // namespace reluva::director
