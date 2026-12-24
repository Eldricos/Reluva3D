// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_session.h"
#include "common/translation.h"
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
 * How far the pack in `packFolder` is with the game's text in `gameFolder`,
 * as its release has it (not as a profile's mods change it), its letters
 * checked against the game's fonts.
 */
Error translationProgress(const GameInfo &game, const std::filesystem::path &gameFolder,
                          const std::filesystem::path &packFolder, TranslationProgress &out);

/**
 * The pack's table a line of the game's `file` is exported to:
 * dialogue.tsv, movies.tsv, journal.tsv, items.tsv, interface.tsv,
 * exits.tsv, or text.tsv for any other.
 */
std::string translationTable(std::string_view file);

/**
 * A pack's lines brought up to the game's text: each of `pack`'s as it is,
 * its translation and the English it was made from kept (an out-of-date
 * line is the translator's to update), then each line of `game` it hasn't
 * got, untranslated, in its table (translationTable), in the game's order.
 */
std::vector<TranslationLine> exportTranslation(const std::vector<TranslatableText> &game,
                                               const std::vector<TranslationLine> &pack);

/**
 * The game's fonts by their uses, for checkTranslation's letters.
 * @param fallback Whether a letter drawn from the font's fallback
 *     (GameFonts::load) counts as drawn; without, only the font's own
 *     and those made of its own letters and accents.
 */
TranslationFonts translationFonts(const GameFonts &fonts, bool fallback = true);

/** A translated line too long for where the game draws it, and by how much. */
struct TranslationOverflow {
    TranslationKey key;
    std::string detail;
};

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
 * `files`, each table `applied` has lines for read with them filled in
 * (fillTranslations), and `pack`'s fonts read in place of the game's
 * (packFonts).
 */
std::unique_ptr<Archive> translatedFiles(std::unique_ptr<Archive> files, std::map<TranslationKey, std::string> applied,
                                         std::shared_ptr<const Archive> pack = nullptr);

/**
 * The font files of `pack` read in the game's place (translatedFiles): those
 * under Interface/Fonts/ that `game` has by the same name, normalized. A
 * font the game hasn't got isn't one its fonts.txt can name.
 */
std::vector<std::string> packFonts(const Archive &pack, const Archive &game);

/** A pack read from its folder: its lines, and its files, for its fonts. */
struct TranslationPack {
    std::vector<TranslationLine> lines;
    std::shared_ptr<const Archive> files;
};

/** Reads the pack in `folder`. */
Error readTranslationFolder(const std::filesystem::path &folder, TranslationPack &out);

/**
 * The session's translation over `files`, the game's files as its mods
 * leave them; nothing done without one. What it shows, and what it can't,
 * is told in `log`.
 */
Error applyTranslation(const ContentSession &session, std::unique_ptr<Archive> &files,
                       std::vector<std::string> *log = nullptr);

/**
 * The pack in `folder` over `files`, as applyTranslation applies a
 * session's, for a tool playing the game outside a profile.
 * @param name The pack's name and language, for `log`.
 */
Error applyTranslationFolder(const std::filesystem::path &folder, const std::string &name,
                             std::unique_ptr<Archive> &files, std::vector<std::string> *log = nullptr);

} // namespace reluva::awe
