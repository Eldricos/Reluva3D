// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::starcraft {

/** A dialog's or a menu's layout, a .bin file of `rez\` (docs/engines/starcraft/formats/dialog.md). */
struct Dialog {
    /** What a part is; the rest are named in the documentation. */
    enum Kind : uint16_t { kDialog = 0, kPicture = 5, kMovieButton = 14, kKinds = 15 };

    struct Rect {
        int left = 0; ///< In pixels, from the dialog's corner; the dialog's own, from the screen's.
        int top = 0;
        int right = 0; ///< The last pixel, not the one after.
        int bottom = 0;
    };

    /** A moving picture laid over a button. */
    struct Movie {
        uint16_t flags = 0;
        std::string file;
        int x = 0; ///< From the button's corner.
        int y = 0;
    };

    /** The dialog itself, or something in it. */
    struct Part {
        uint16_t kind = 0;
        int16_t id = 0; ///< What the program knows it by.
        Rect place;
        uint32_t flags = 0;
        std::string text; ///< A picture's is its file. May start with the letter that's its key.
        std::vector<Movie> movies;
    };

    std::vector<Part> parts; ///< The dialog first, then what's in it, in the file's order.

    Error open(std::span<const uint8_t> data);
};

} // namespace reluva::starcraft
