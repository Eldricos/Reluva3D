// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 4 and 5's help, story and endings, set on pages with pictures.
// See docs/engines/keen/formats/galaxy-texts.md.

#include "common/types.h"
#include "engines/keen/galaxy/graphics.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen::galaxy {

/** What a page has on it, each thing at its place on the 320x200 screen. */
struct TextPage {
    /** A word, its left end and top. */
    struct Word {
        int x = 0;
        int y = 0;
        uint8_t color = 0;
        std::string text;
    };
    /** One of the game's pictures. */
    struct Image {
        int x = 0;
        int y = 0;
        size_t picture = 0; ///< In Graphics::pictures.
        int ticks = 0;      ///< How long after what's before it it comes, in 70ths of a second.
    };
    /** A part of the page that's cleared. */
    struct Bar {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };
    std::vector<Word> words;
    std::vector<Image> images;
    std::vector<Bar> bars; ///< In the background's colour.
    /** The order they're drawn in: each is the next of its list. */
    enum class Part : uint8_t { kWord, kImage, kBar };
    std::vector<Part> order;
};

/** What a page is drawn on. */
constexpr uint8_t kPageColor = 4;

/** Sets a text on its pages, as the game does as they're turned. */
Error layOutText(std::span<const uint8_t> text, const Graphics &graphics, std::vector<TextPage> &out);

/**
 * Draws a page in the frame that the help has round it.
 * @param frame    GraphicsLayout::frame.
 * @param numbered Whether the frame has a place for the page's number.
 * @param parts    How many of its parts to draw, of TextPage::order.
 */
Picture drawPage(const TextPage &page, const Graphics &graphics, size_t frame, bool numbered = true,
                 size_t parts = SIZE_MAX);

} // namespace reluva::keen::galaxy
