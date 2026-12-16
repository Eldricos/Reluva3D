// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {
struct Rect;
}

namespace reluva::font {

// A small built-in bitmap font (Reluva's own, drawn for it) for tools and
// data viewers that need to show text: printable ASCII in 5x9 cells (7 rows
// above the baseline, 2 below), with Western European accented letters
// and ligatures. Common typographic symbols have plain ASCII forms.

/** Pixels per character and per line, before scaling. */
///@{
constexpr int kAdvance = 6;
constexpr int kLineHeight = 11;
constexpr int kCapHeight = 7;
///@}

/** Spacing between the built-in font's glyphs. */
enum class Spacing { kFixed, kProportional, kTabular };

/** Alternate glyphs for small desktop controls and score displays. */
enum class Face { kDefault, kDesktop };

/** Stroke weight of the rasterized glyphs. */
enum class Weight { kRegular, kBold };

/** Fits the built-in bitmap glyphs to pixel dimensions without depending on a system font. */
struct RasterFont {
    int advance = kAdvance;
    int capHeight = kCapHeight;
    Spacing spacing = Spacing::kFixed;
    Face face = Face::kDefault;
    Weight weight = Weight::kRegular;

    /** Maximum ink height in pixels, including descenders. */
    int inkHeight() const;
    /** Horizontal advance in pixels. */
    int measure(std::string_view utf8) const;
    /** Draws UTF-8 within the given pixel bounds. */
    void draw(Surface &surface, int x, int y, std::string_view utf8, Color color, Rect clip) const;
};

/**
 * Draws UTF-8 text with its top-left corner at (x, y) into an RGBA32
 * surface (nothing into another), clipped to it, each font pixel `scale`
 * pixels square.
 * @return The x after the last character.
 */
int drawText(Surface &surface, int x, int y, std::string_view utf8, Color color, int scale = 1,
             Spacing spacing = Spacing::kFixed);

/** Pixel advance of proportional text at scale 1. */
int measureProportionalText(std::string_view utf8);

/** The number of characters drawText draws for the text. */
size_t length(std::string_view utf8);

/**
 * `utf8` broken at its spaces into lines of at most `room` characters; a
 * word longer than that is a line of its own, uncut.
 */
std::vector<std::string> wrapWords(std::string_view utf8, size_t room);

} // namespace reluva::font
