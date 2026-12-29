// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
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

/** The rows and columns of the font's cell. */
///@{
constexpr int kGlyphRows = 9;
constexpr int kGlyphColumns = 5;
///@}

/** A glyph's rows in the font's cell, top first: bit 4 the leftmost of its five columns. */
using Glyph = std::array<uint8_t, kGlyphRows>;

/**
 * The font's own glyph for a letter, those it builds of its own
 * (accented letters, `ß`, `Œ`, `Æ`) among them; none for a letter it
 * draws a stand-in for (a Latin letter without its accent, or `?`).
 */
std::optional<Glyph> fontGlyph(uint32_t letter);

/**
 * Glyphs for letters the font has none of its own for (T28): a
 * translation's, built of the font's letters or made of its font.ttf;
 * none where it has none either, and the stand-in is drawn.
 */
using ExtraLetters = std::function<std::optional<Glyph>(uint32_t)>;

/**
 * Draws and measures with `letters` where the font has no glyph of its
 * own, everywhere, until replaced; empty: none. For the game being
 * played: set it while nothing is drawn, as one thread draws.
 */
void setExtraLetters(ExtraLetters letters);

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
    /** As measure, with `letters` where the font has no glyph of its own, not setExtraLetters's. */
    int measure(std::string_view utf8, const ExtraLetters &letters) const;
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
 * `utf8` as a column `width` characters wide, by letter rather than byte
 * (printf's `%-*.*s` would split a letter of more than one): cut to that
 * many, unless `cut` is false, and padded with spaces to it.
 */
std::string column(std::string_view utf8, size_t width, bool cut = true);

/**
 * `utf8` broken at its spaces into lines of at most `room` characters; a
 * word longer than that is a line of its own, uncut.
 */
std::vector<std::string> wrapWords(std::string_view utf8, size_t room);

} // namespace reluva::font
