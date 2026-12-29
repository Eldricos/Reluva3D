// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Elite Force's text for a translation pack (T19): the strings of its
// ext_data tables, by file and key, written into copies laid over the
// files the game mounts. See docs/common/translation.md#elite-force.

#include "common/archive.h"
#include "common/text.h"
#include "common/translation_files.h"
#include "graphics/text_letters.h"

#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::idtech3::eliteforce {

/**
 * The most bytes of a quoted string the game's parser keeps (ui.qvm
 * 114797, efuix86.dll 0x40003d16); a longer one shows the wrong part of
 * itself.
 */
inline constexpr size_t kStringBytes = 1024;
/** Where a translation's files are searched: before every other archive. */
inline constexpr int kTranslationPriority = std::numeric_limits<int>::max();

/** A letter's place in a font's picture, as fonts.dat gives it: a length of -1 for none. */
struct FontEntry {
    int x = 0;
    int y = 0;
    int length = -1;
    bool operator==(const FontEntry &) const = default;
};

/**
 * The rows the game draws of a letter's place, for the tiny, medium and
 * big fonts, from its top, but for Windows-1252's accented letters, given
 * more (ui.qvm 3838, 4109, 4377).
 */
inline constexpr int kFontHeights[] = {10, 16, 24};

/** fonts.dat and its three pictures made for a pack's text (fontsForText). */
struct FontsForText {
    std::string fonts;                           ///< ext_data/fonts.dat
    std::vector<std::vector<uint8_t>> pictures;  ///< chars_tiny, chars_medium, chars_big, as TGA
    std::vector<std::vector<FontEntry>> entries; ///< each font's, by byte
    std::vector<int> unplaced;                   ///< each font's letters with no room in its picture
    std::vector<int> cut; ///< each font's letters with ink past the rows the game draws of their byte
    bool changed = false; ///< whether any font's letters are other than the game's
};

/**
 * The game's fonts in `files` for a pack's text, in `lettering.text`
 * (T25): each byte at its letter, its place the font's own where the font
 * has the letter, else a letter built of its parts or made of
 * `lettering.made`, and none where neither is, so the game draws
 * nothing. Where a font gains letters its picture is packed again from
 * the top left, the letters kept copied as they are, those added after;
 * one left no room has none. A letter is
 * placed for the rows the game draws of its byte (kFontHeights, more for
 * Windows-1252's accented letters): what it has past them, such as Ё's
 * dots at 0xA8, which is given no more, is cut.
 */
Error fontsForText(const Archive &files, const FontLettering &lettering, FontsForText &out);

/** The menus' fields' letters made for a pack's text (charsGridForText). */
struct CharsGridForText {
    std::vector<uint8_t> picture; ///< gfx/2d/charsgrid_med, as TGA
    int missing = 0;              ///< the code page's letters with no glyph: drawn as nothing
    bool changed = false;         ///< whether any byte's letter is other than the game's
};

/**
 * The picture the menus' fields draw a byte from (gfx/2d/charsgrid_med)
 * for a pack's text (T39): a 16 by 16 grid whose cell is the byte, its
 * left 8 by 16 pixels drawn (ui.qvm 5171). Each byte gets its letter in
 * `lettering.text`, the game's own glyph where it has the letter, else
 * one built of its parts or made of `lettering.made`; a cell whose
 * letter neither font has is emptied.
 */
Error charsGridForText(const Archive &files, const FontLettering &lettering, CharsGridForText &out);

/** What the id Tech 3 engine knows of Elite Force's text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The text tables and fonts `set` holds, each as the game reads it: the
 * English names (`name.dat`), which the game reads unless g_language
 * names another language. Reads through `set`, which it keeps.
 */
std::unique_ptr<Archive> textFiles(std::shared_ptr<const SearchSet> set);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over what `set` mounts: the tables it changes, and the pack's
 * fonts, added to `set` at kTranslationPriority. Without a translation
 * nothing is done; what it shows, and what it can't, is told in `log`.
 * @param typed Given the code page the game's text is in, where not null:
 *     the pack's with a translation, none without.
 */
Error translateMounted(SearchSet &set, const ContentSession *session, const std::filesystem::path &packFolder,
                       std::vector<std::string> *log = nullptr, std::optional<text::CodePage> *typed = nullptr);

} // namespace reluva::idtech3::eliteforce
