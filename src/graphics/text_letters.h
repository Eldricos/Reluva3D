// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/bitmap_letters.h"
#include "graphics/made_letters.h"
#include "common/text.h"
#include "common/types.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>

namespace reluva {

class TranslationAdapter;
struct TranslationLettering;

/**
 * The glyphs a game's text is drawn in with one of its bitmap fonts (T24):
 * a byte of the text is its code page's letter, drawn as the font's own or
 * built letter (BitmapLetters), or else as one made of the pack's TrueType
 * font (MadeLetters). The game's own text is Windows-1252's.
 *
 * Not for use from two threads at once, as BitmapLetters and MadeLetters.
 */
class TextLetters {
public:
    TextLetters() = default;
    /**
     * @param letters The font's, by code point: its own glyphs in the code
     *     page of its file's bytes (glyphsInCodePage), and those built.
     * @param made Of the pack's font.ttf, for this font; null without one.
     */
    TextLetters(std::shared_ptr<const BitmapLetters> letters, text::CodePage textCodePage,
                std::shared_ptr<const MadeLetters> made = nullptr);

    /** The letter a byte of the text is. */
    uint32_t letter(uint8_t byte) const { return text::codePageCodePoint(_codePage, byte); }
    /** The glyph for a byte of the text; null where neither font has it. */
    const BitmapGlyph *glyph(uint8_t byte) const;
    /** Whether glyph(byte) is a made one: the font has it neither of its own nor built. */
    bool made(uint8_t byte) const;
    text::CodePage codePage() const { return _codePage; }

private:
    std::shared_ptr<const BitmapLetters> _letters;
    text::CodePage _codePage = text::CodePage::kWindows1252;
    std::shared_ptr<const MadeLetters> _made;
};

/**
 * What a font read for a game's text needs to draw it (T24): the code
 * pages of the text's bytes and of the font file's, and the pack's
 * TrueType font. By default the game's own: Windows-1252 text, a
 * Windows-1252 font, nothing made.
 */
struct FontLettering {
    text::CodePage text = text::CodePage::kWindows1252;
    text::CodePage font = text::CodePage::kWindows1252;
    std::shared_ptr<ttf::Font> made; ///< the pack's font.ttf; null without one

    /** The font's own glyphs by code point, of its glyphs by byte (glyphsInCodePage). */
    BitmapLetters::Glyphs glyphs(std::function<const BitmapGlyph *(uint8_t)> byByte) const {
        return glyphsInCodePage(std::move(byByte), font);
    }
    /** The text's glyphs in the font whose letters are `letters`, with those made of `made` for it. */
    TextLetters textLetters(std::shared_ptr<const BitmapLetters> letters) const;
};

/** What the font in `file` needs, in a game started with `lettering`, `made` its pack's font.ttf. */
FontLettering fontLettering(const TranslationLettering &lettering, std::shared_ptr<ttf::Font> made,
                            std::string_view file);

/**
 * `font`'s letters made for the bitmap font whose letters are `letters`,
 * to its measure (measureBitmapFont); null where `font` is, or the bitmap
 * font has no H to be measured by.
 */
std::shared_ptr<const MadeLetters> madeLettersFor(std::shared_ptr<ttf::Font> font, const BitmapLetters &letters);

/**
 * The pack's font.ttf (packLettersFont), of an adapter for a pack
 * (TranslationAdapter::forPack); null, with success, for another adapter
 * or where the pack has none.
 */
Error lettersFont(const TranslationAdapter &adapter, std::shared_ptr<ttf::Font> &out);

/**
 * Whether a font draws a letter of the pack's text, for its check
 * (TranslationFonts), as TextLetters draws it: a letter of the adapter's
 * code page that the font has, of its own or built (`letters`, read as
 * FontLettering reads them), or that is made of `made`, the pack's
 * font.ttf (lettersFont), where not null. `letters` is kept.
 */
std::function<bool(uint32_t)> translationFontLetters(const TranslationAdapter &adapter,
                                                     std::shared_ptr<const BitmapLetters> letters,
                                                     std::shared_ptr<ttf::Font> made);

} // namespace reluva
