// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/bitmap_letters.h"

#include "common/types.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace reluva {

class Archive;

namespace ttf {
class Font;
} // namespace ttf

/**
 * What a bitmap font's own letters measure, for letters made of a
 * TrueType font to sit among them (T23): a–z, A–Z and 0–9 read, an H
 * needed.
 */
struct BitmapFontMeasure {
    int height = 0;   ///< every glyph's, as BitmapGlyph's
    int baseline = 0; ///< the lowest row of an H's ink
    int capitals = 0; ///< the rows of an H's ink
    int left = 0;     ///< the clear columns before a letter's ink, most often
    int spacing = 0;  ///< the clear columns after it, most often
    uint8_t clear = 0;
    std::vector<uint8_t> ink; ///< a row each: the value the letters' pixels there most often have
    /**
     * A row each, as `ink`: of the letters' pixels on their edge (beside
     * a clear one or the glyph's side), and of those inside, where the
     * font outlines its letters in a colour of its own (T25).
     */
    ///@{
    std::vector<uint8_t> edge;
    std::vector<uint8_t> fill;
    ///@}
    bool operator==(const BitmapFontMeasure &) const = default;
};

/** The measure of the font whose own glyphs `glyphs` gives; none without an H with ink. */
std::optional<BitmapFontMeasure> measureBitmapFont(const BitmapLetters::Glyphs &glyphs, uint8_t clear);

/**
 * Letters of a TrueType font drawn as a bitmap font's (T23): at the size
 * whose H is as tall as the font's, on its baseline, between its margins,
 * a pixel the font's ink where the letter covers half of it, or is a thin
 * stroke's middle, in the colour the font's letters have in that row:
 * their edge's on the made letter's edge, their inside's within it, so
 * that a font's outline is drawn too (T25). Ink over the glyph's top or
 * under its bottom is cut. A font with shadows or grey levels is drawn in
 * its letters' commonest edge and inside.
 *
 * Not for use from two threads at once: made letters are kept.
 */
class MadeLetters {
public:
    MadeLetters(std::shared_ptr<ttf::Font> font, BitmapFontMeasure measure);
    ~MadeLetters();
    MadeLetters(const MadeLetters &) = delete;
    MadeLetters &operator=(const MadeLetters &) = delete;

    /** The letter made, or null where the TrueType font can't draw it, or it has no ink. */
    const BitmapGlyph *glyph(uint32_t letter) const;
    /** The TrueType size chosen, as ttf::Font's; 0 if no size gives an H with ink. */
    float size() const { return _size; }
    const BitmapFontMeasure &measure() const { return _measure; }

private:
    std::optional<BitmapGlyph> make(uint32_t letter) const;

    std::shared_ptr<ttf::Font> _font;
    BitmapFontMeasure _measure;
    float _size = 0;
    int _baselineRow = 0; // the glyph's row the TrueType baseline is at: its H's half-covered feet on the font's
    mutable std::map<uint32_t, std::optional<BitmapGlyph>> _made;
};

/** A translation pack's font, its game's fonts' missing letters made of it (T23). */
inline constexpr std::string_view kPackLettersFont = "font.ttf";

/**
 * The pack's kPackLettersFont; null, with success, where it has none.
 * Fails if it can't be read, or isn't TrueType.
 */
Error packLettersFont(const Archive &pack, std::shared_ptr<ttf::Font> &out);

} // namespace reluva
