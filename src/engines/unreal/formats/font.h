// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// UE1 fonts (class Font): pages of characters, each page a texture and
// each character a rectangle on it. See docs/engines/unreal/games/ds9fallen/formats/font.md.

#include "common/types.h"
#include "engines/unreal/formats/package_set.h"
#include "graphics/bitmap_letters.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::unreal {

/**
 * The package a translation pack's fonts are in (Textures/TranslationFonts.utx):
 * a Font of its drawn in place of the game's of that name.
 */
inline constexpr const char *kTranslationFontPackage = "TranslationFonts";
/**
 * Where a translation pack's TrueType font (kPackLettersFont) is put over
 * the game's files, by Reluva, for the letters its fonts lack to be made of
 * (T24); not a file of the game's.
 */
inline constexpr const char *kLettersFontFile = "Reluva/font.ttf";

/** A character's rectangle on its page's texture, in texels. */
struct FontCharacter {
    int32_t u = 0;
    int32_t v = 0;
    int32_t width = 0;
    int32_t height = 0;
};

/** A page of characters, all on one texture. */
struct FontPage {
    ObjectRef texture;
    std::vector<FontCharacter> characters;
};

/** A Font object: character `c` is on page c / charactersPerPage. */
struct Font {
    std::vector<FontPage> pages;
    int charactersPerPage = 256;
    /**
     * A character's rectangle, and its page in `page` if given; nullptr for
     * one past the pages or past its page's characters.
     */
    const FontCharacter *character(uint32_t c, const FontPage **page = nullptr) const;
};

/**
 * Reads a Font object, its pages' textures resolved through `packages`.
 * Fails on more than 256 pages, or data that runs past the end.
 */
Error readFont(const PackageSet &packages, const Package &package, int exportIndex, Font &out);

/**
 * A font's letters, its own and those it lacks built of them (T12): letter
 * c's own is its character c, on any of its pages (a pack's font's Greek
 * or Cyrillic too, T24), where that has a size. Its glyphs are indices into `colours`, 0 clear
 * (the page textures' colour 0), each as tall as the font's tallest with
 * `raised` clear rows above: room for an accent over a capital, which the
 * HUD's small fonts draw from their glyphs' top row.
 */
struct FontLetters {
    std::shared_ptr<const BitmapLetters> letters;
    std::vector<std::array<uint8_t, 4>> colours;
    int raised = 0; // drawn this many rows higher than the font's own
};
/** Reads them from the font's pages; none if a page doesn't decode or has over 255 colours. */
FontLetters fontLetters(const PackageSet &packages, const Font &font);
/** A built glyph as an image, in its font's colours. */
image::Image glyphImage(const FontLetters &letters, const BitmapGlyph &glyph);

} // namespace reluva::unreal
