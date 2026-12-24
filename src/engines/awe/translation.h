// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_session.h"
#include "common/translation.h"
#include "common/translation_files.h"
#include "common/types.h"
#include "engines/awe/games.h"
#include "engines/awe/ui/game_text.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A translation pack (common/translation.h) over Orient Express's text
// (T3): the game's tables under Text\ have a Translation column after each
// column of text, which the game shows in the text's place, so a pack is
// applied by filling those cells as a table is read. See
// docs/common/translation.md.

namespace reluva::awe {

/**
 * Every line of text in the tables under `text/` that a translation can
 * replace: each cell of a column followed by a Translation column, not
 * empty, not "0" and not an item's name as `text/itemlist.txt`'s
 * Flipped Description (a print card's match, which the game compares). A dialogue or movie line (a table with a Line
 * column) is keyed by its Name, Conver., Thread and Nest; any other row
 * by its first cell. The second row with the same key adds " #2", and so
 * on, in the table's order. The column is the text column's heading.
 */
std::vector<TranslatableText> translatableText(const Archive &files);

/**
 * Whether the game shows a pack: Orient Express, whose tables' Translation
 * columns are read as the original program reads them. And Then There Were
 * None's dialogue keeps its translations apart, not yet read.
 */
bool showsTranslations(std::string_view gameId);

/**
 * The adapter for `game`'s text (common/translation_files.h): its tables'
 * lines, written into their Translation cells, its fonts and its boxes.
 */
std::shared_ptr<const TranslationAdapter> translationAdapter(const GameInfo &game);

/**
 * The pack's table a line of the game's `file` is exported to:
 * dialogue.tsv, movies.tsv, journal.tsv, items.tsv, interface.tsv,
 * exits.tsv, or text.tsv for any other.
 */
std::string translationTable(std::string_view file);

/**
 * The game's fonts by their uses, for checkTranslation's letters.
 * @param fallback Whether a letter drawn from the font's fallback
 *     (GameFonts::load) counts as drawn; without, only the font's own
 *     and those made of its own letters and accents.
 */
TranslationFonts translationFonts(const GameFonts &fonts, bool fallback = true);

/** How the game lays out text where a translation may not fit; either empty if its font isn't there. */
struct TranslationMeasure {
    std::function<int(const std::string &)> dialogueRows; ///< a dialogue line's or subtitle's rows in its box
    std::function<int(const std::string &)> exitWidth;    ///< an exit's label's width in pixels
};

/**
 * The game's measures, by its fonts.
 * @param wrap The dialogue box's width (DialogueTables::wrap).
 */
TranslationMeasure translationMeasure(const GameFonts &fonts, int wrap);

/**
 * The translations that won't fit where the game draws them, where that's
 * known: a dialogue line or subtitle needing more rows than any of the
 * game's English lines; an exit's label wider than the widest English one.
 * The game's boxes were made for its English, so that is the limit taken.
 */
std::vector<TranslationOverflow> overlongTranslations(const std::vector<TranslatableText> &game,
                                                      const std::map<TranslationKey, std::string> &applied,
                                                      const TranslationMeasure &measure);

/**
 * A table's file with each line `applied` has for it in its Translation
 * cell, quoted where the cell needs it; every other byte as it was, in
 * UTF-16 with a byte order mark. `filled` counts the cells.
 * @param file The table's name, normalized.
 */
Error fillTranslations(std::string_view file, const std::vector<uint8_t> &table,
                       const std::map<TranslationKey, std::string> &applied, std::vector<uint8_t> &out,
                       size_t *filled = nullptr);

/**
 * The font files of `pack` read in the game's place (translatedFiles): those
 * under Interface/Fonts/ that `game` has by the same name, normalized. A
 * font the game hasn't got isn't one its fonts.txt can name.
 */
std::vector<std::string> packFonts(const Archive &pack, const Archive &game);

} // namespace reluva::awe
