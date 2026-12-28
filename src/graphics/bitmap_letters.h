// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/text.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace reluva {

/**
 * A glyph of a bitmap font: a byte a pixel (a palette index, a level of
 * grey, whatever the font's are), rows top first, the font's clear value
 * where nothing is drawn. A font's glyphs are all of its height.
 */
struct BitmapGlyph {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;
    bool operator==(const BitmapGlyph &) const = default;
};

/**
 * A bitmap font's letters, those it lacks built of its own (T8): a letter
 * of Latin-1 or Latin Extended-A made of a base and an accent
 * (letterParts) is the font's base letter with an accent taken from one
 * of its letters with that accent (é less its e gives é's acute, for ó),
 * or else its spacing accent or the ASCII mark like it (´ or ', ` ^ ~ ¨
 * or ", ° for a ring, ¸ or , for a cedilla, ¯ or - for a macron, ˙ or .
 * for a dot, ’ or ' for ď's caron). A caron is a circumflex turned over, a
 * double acute two acutes, an ogonek a cedilla turned round, where the
 * font has none of its own. The accent's pixels are the font's, so its
 * colours are. Without room above a capital, the accent is drawn as high
 * as the glyph goes, over the letter's top if it must. Đ is the font's
 * Ð, the same shape.
 *
 * Not for use from two threads at once: built letters are kept.
 */
class BitmapLetters {
public:
    /** The font's own glyph for a code point, or null if it hasn't got one. */
    using Glyphs = std::function<const BitmapGlyph *(uint32_t)>;

    explicit BitmapLetters(Glyphs glyphs, uint8_t clear = 0);

    /** Whether the font draws `letter`: its own glyph, or one built. */
    bool has(uint32_t letter) const { return glyph(letter) != nullptr; }
    /** Whether `letter` is drawn built, the font having none of its own. */
    bool builds(uint32_t letter) const;
    /** The font's own glyph for `letter`, or one built; null if neither. */
    const BitmapGlyph *glyph(uint32_t letter) const;
    /** The value of the font's pixels where nothing is drawn. */
    uint8_t clear() const { return _clear; }

private:
    struct Accent {
        BitmapGlyph ink; // cut to its pixels
        int gap = 0;     // the clear rows between it and its letter
    };
    const BitmapGlyph *own(uint32_t letter) const;
    std::optional<BitmapGlyph> base(uint32_t letter) const;
    std::optional<Accent> accent(uint32_t mark, bool capital, int depth = 0) const;
    std::optional<Accent> fromLetters(uint32_t mark, bool capital) const;
    std::optional<BitmapGlyph> build(uint32_t letter) const;

    Glyphs _glyphs;
    uint8_t _clear;
    mutable std::map<uint32_t, std::optional<BitmapGlyph>> _built;
};

/**
 * Glyphs by code point, for BitmapLetters, of a font whose glyphs are by
 * byte, its bytes `codePage`'s letters (T23): a pack's own font in its
 * code page, a game's in Windows-1252's.
 */
BitmapLetters::Glyphs glyphsInCodePage(std::function<const BitmapGlyph *(uint8_t)> byByte, text::CodePage codePage);

/**
 * Whether a font draws a letter of a game's text given in `textCodePage`,
 * for a translation's check (TranslationFonts): the letter is at the same
 * byte of `fontCodePage`, the code page whose letters `letters` were read
 * as (codePageShows), and the font has it or builds it. `letters` is kept.
 */
std::function<bool(uint32_t)> bitmapFontLetters(std::shared_ptr<const BitmapLetters> letters,
                                                text::CodePage textCodePage, text::CodePage fontCodePage);

} // namespace reluva
