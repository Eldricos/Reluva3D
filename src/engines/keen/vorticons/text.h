// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 1 to 3's help, story and other long texts, broken into lines.
// See docs/engines/keen/formats/vorticons-texts.md.

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen::vorticons {

/** A line of a text as the game shows it. */
struct TextLine {
    std::string text;       ///< A byte to a character, each a number in Graphics::glyphs.
    bool highlight = false; ///< Shown with the glyphs 128 further on, white on blue.
};

/** How many characters are to a line in the game's window. */
constexpr int kTextColumns = 38;

/** How many of `data`'s bytes a text takes, its end's mark with them; 0 if it has none. */
size_t textSize(std::span<const uint8_t> data);

/** A text's lines, broken at spaces where they'd be longer than `columns`. */
std::vector<TextLine> layOutText(std::span<const uint8_t> text, int columns = kTextColumns);

} // namespace reluva::keen::vorticons
