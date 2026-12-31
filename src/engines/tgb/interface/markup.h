// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/formats/font.h"
#include "engines/tgb/interface/painter.h"
#include "graphics/draw.h"
#include "image/image.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A page of text with tags in it, "<font:Arial:14>", laid out in lines as
// the program does it (docs/engines/tgb/games/majestymanor/systems/interface.md).

namespace reluva::tgb {

/** A text laid out to a width: its pieces, each with its place from the page's top left. */
struct TextPage {
    struct Piece {
        Point at;
        std::string text;
        const Font *font = nullptr;
        Colour colour;
        Point shadow; ///< How far off its shadow is; none at (0, 0).
        Colour shadowColour;
        bool isLink = false; ///< Underlined, and in the colour of links.
    };
    struct Picture {
        Rect area;
        std::shared_ptr<const image::Image> image;
    };
    std::vector<Piece> pieces;
    std::vector<Picture> pictures;
    int height = 0;

    void draw(Painter &painter, Point at, const TextColours *colours) const;
};

/** What a page starts with, and where its fonts and pictures come from. */
struct PageStart {
    const Font *font = nullptr;
    Colour colour;
    Colour linkColour;
    int justify = 0; ///< Profile::Justify.
    std::function<const Font *(const std::string &name, int size)> findFont;
    std::function<std::shared_ptr<const image::Image>(const std::string &name)> findPicture;
};

TextPage layOut(std::string_view text, int width, const PageStart &start);

} // namespace reluva::tgb
