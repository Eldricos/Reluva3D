// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Need for Speed III's and II SE's text for a translation pack (T31): their
// string tables, NFS III's menus' lines and cars' text, written into copies
// laid over the game as a mod's files are, with the fonts written with the
// pack's letters. See docs/common/translation.md#the-need-for-speeds.

#include "common/archive.h"
#include "common/text.h"
#include "common/translation_files.h"
#include "engines/nfs/formats/ffn.h"
#include "engines/nfs/folders.h"
#include "graphics/text_letters.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::nfs {

/**
 * The most letters NFS III's titles' alphabet holds, its space first: the
 * program makes the titles' glyphs at codes 0xE0 on (0x4d9484), in tables
 * of 270 (0x8b763c, 0x8b774a, 0x8b7858, 0x8b7966) that the other fonts'
 * 224 fill below them.
 */
inline constexpr size_t kTitleLetters = 46;

/** What the nfs engine knows of the games' text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The language the game reads its text in, as its files' ending: `eng`,
 * `ger`, `fre`, `spa`, `ita` or `swe`, by `install.win`'s first line
 * (NFS III's whole, at 0x472250; NFS II SE's after its first three
 * characters); `eng` without one.
 */
std::string gameLanguage(const std::filesystem::path &install);

/**
 * The game's English text and its fonts, each as the game finds it: in
 * the highest of `folders.layers` that has it, then the install, then the
 * CD. A car's text in its `car.viv` is named as in the archive, after the
 * archive's name: `gamedata/carmodel/<car>/car.viv/fedata.eng`.
 */
std::unique_ptr<Archive> textFiles(const GameFolders &folders);

/**
 * `font`, an .ffn file, for a pack's text in `lettering.text`: each byte at
 * its letter, the font's own glyph where it has the letter, else one built
 * of its parts or made of `lettering.made`; none where neither is, which
 * draws nothing. A glyph that is one of its own drawn at another byte
 * takes that one's place and spacing. A small letter's byte less 0x20,
 * which is the byte the program puts it at in capitals (0x4d9348), draws
 * its capital where the code page has no letter there (Greek's ς).
 * @param titles For NFS III's titles' font, which the program loads only
 *     to draw the titles' letters (0x4d943f): a small letter the program
 *     leaves as it is in capitals (below 0xE0, but a to z) drawn as its
 *     capital.
 * @param drawn For a font whose glyphs the program copies to a texture
 *     with little room (kCachedFont): the bytes to keep, those the text
 *     draws and the letters a player types. Any other past 0x7F is left
 *     empty and without width, so those kept fit.
 */
Error fontForText(const std::vector<uint8_t> &font, const FontLettering &lettering, std::vector<uint8_t> &out,
                  bool titles = false, const std::string *drawn = nullptr);

/**
 * The font NFS III copies each glyph of, 0x20 to 0xFF, to rows 128 to 255
 * of a 256-pixel texture at its start (0x4d94d3, 0x4d9240).
 */
inline constexpr const char *kCachedFont = "arial10b";

/** The titles' alphabet NFS III's English draws its titles with (0x5494fc). */
inline constexpr std::string_view kEnglishTitles = " ABCDEFGHIJKLMNOPQRSTUVWXYZ";

/** What NFS III's copy of the titles' and kCachedFont's glyphs loses. */
struct GlyphCache {
    std::string titles; ///< the alphabet's letters, as given, lost
    std::string cached; ///< kCachedFont's bytes lost
};

/**
 * Where NFS III copies its glyphs to a 256-pixel texture at its start
 * (0x4d93a2): the titles' letters of `alphabet` in `titleFont` (.ffn
 * files) from row 0, then `cachedFont`'s 0x20 to 0xFF from row 128
 * (0x4d94e0). Each glyph is its advance and a pixel wide (0x4efe50) and
 * as tall as its picture's box with the line's top (0x4f0b60), the space
 * and a glyph the font hasn't none. A row ends where a glyph and 4 more
 * pixels pass 255 (0x4d92ad); it moves down by the tallest glyph since
 * the last row ended, the one ending it counted, and the titles' last
 * row's carried into the cached font's first (0x564178 isn't cleared
 * between). A glyph is lost where a later one is copied over it or it
 * passes the texture's foot. Measured: the game's own tables (heights
 * 0x8b763c, rows 0x8b774a, columns 0x8b7858) with the retail fonts and
 * three packs.
 */
GlyphCache glyphCache(const std::vector<uint8_t> &titleFont, std::string_view alphabet,
                      const std::vector<uint8_t> &cachedFont);

/** NFS III's titles' alphabet for the text of `strings`, and the letters it leaves out. */
struct TitleAlphabet {
    std::string letters; ///< the space, then up to kTitleLetters - 1 letters, in their bytes' order
    std::string left;    ///< letters the text has past those, the least used: drawn as spaces
    std::string byUse;   ///< the letters past the space, the most used first
};

/**
 * The titles' alphabet for `strings`, bytes in `codePage`: each letter as
 * the program puts it in capitals (0x4d9320: a byte from 0xE0 less 0x20,
 * `a` to `z` as `A` to `Z`), those the text uses most where they're more
 * than its room.
 */
TitleAlphabet titleAlphabet(const std::vector<std::string> &strings, text::CodePage codePage);

/**
 * `alphabet` fitted to the titles' room in NFS III's copy (glyphCache):
 * its letters after the space tallest first in `titleFont`, so the last row, carried into
 * `cachedFont`'s first, is of the shortest, and while one is lost the
 * least used left out, drawn as spaces.
 */
void fitTitleAlphabet(TitleAlphabet &alphabet, const std::vector<uint8_t> &titleFont,
                      const std::vector<uint8_t> &cachedFont);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over the game in `folders`: the files it changes written into
 * `folder` (emptied first), the tables by the name of the game's language
 * (gameLanguage), a car's text in a copy of its `car.viv`, and the fonts
 * written with the pack's letters; that folder added on top of
 * `folders.layers`, and NFS III's titles' alphabet set in
 * `folders.titleAlphabet`. Without a translation nothing is done; what it
 * shows, and what it can't, is told in `log`.
 */
Error translateFiles(GameFolders &folders, const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, std::vector<std::string> *log = nullptr);

} // namespace reluva::nfs
