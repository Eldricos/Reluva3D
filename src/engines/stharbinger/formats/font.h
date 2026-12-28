// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/bitmap_letters.h"
#include "graphics/text_letters.h"
#include "graphics/draw.h"
#include "common/stream.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stharbinger {

/**
 * The game's bitmap fonts (`art\short.fnt` for the conversation menu,
 * `art\han.fnt`). Format: u16 count, then for each character from 0x20:
 * u8 height, u8 width (the advance), u8 length, then `length` bytes of
 * 1-bit rows, most significant bit first, each row starting on a byte.
 * Text is Windows-1252 (a translation's, T13), or a pack's code page
 * (T24), whose letters a pack's own font has at their bytes: a letter the
 * font lacks is built of its own letter and accent (BitmapLetters), or
 * made of the pack's TrueType font (TextLetters), or else drawn as the
 * space.
 */
class Font {
public:
    /**
     * Reads a .fnt; false, leaving the font empty, if it's cut short or has
     * no or over 224 characters.
     * @param otherShapes Characters whose glyphs are something else (han.fnt's
     *     ` is an underlined B): not lent as accents, nor counted as drawn.
     * @param lettering The code pages of the text and of the font's file,
     *     and the pack's TrueType font, for a translation's text.
     */
    bool load(SeekableReadStream &stream, std::string_view otherShapes = {}, const FontLettering &lettering = {});
    /** Whether no font has been loaded. */
    bool empty() const { return _glyphs.empty(); }

    /** The height of the space character. */
    int getLineHeight() const { return _glyphs.empty() ? 0 : _glyphs[0].height; }
    /** How wide `text` is, in pixels. */
    int getStringWidth(const std::string &text) const;

    /** How many rows of `text`'s ink are drawn above the y it's drawn at: a built capital's accent. */
    int inkAbove(const std::string &text) const;

    /** Draws `text` with a drop shadow one pixel right and down, as DEEP.EXE does. */
    void drawString(Surface &dst, int x, int y, const std::string &text, uint8_t color, uint8_t shadow) const;

    /**
     * Its letters by code point, its own (in its file's code page) and those built of them, each
     * raised() clear rows above its own glyph's (1 ink, 0 clear); null if
     * the font isn't loaded.
     */
    std::shared_ptr<const BitmapLetters> letters() const { return _letters; }
    /**
     * The clear rows above each of letters()'s: room for an accent over a
     * capital, which the fonts draw from their top row.
     */
    int raised() const { return _raised; }

private:
    // A glyph to draw, `raised` rows above where its row 0 is drawn.
    struct Drawn {
        const BitmapGlyph *glyph = nullptr;
        int raised = 0;
    };

    Drawn getGlyph(char c) const;
    static void drawGlyph(Surface &dst, int x, int y, const BitmapGlyph &g, uint8_t color, bool shadow);

    std::vector<BitmapGlyph> _glyphs; // from 0x20, as the file has them
    std::shared_ptr<const BitmapLetters> _letters;
    TextLetters _text;
    text::CodePage _fontCodePage = text::CodePage::kWindows1252;
    bool _byByte = true; // the text's bytes are the glyphs': the same code page
    int _raised = 0;
};

} // namespace reluva::stharbinger
