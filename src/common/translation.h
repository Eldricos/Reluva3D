// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/text.h"
#include "common/types.h"

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

class Archive;

/** A translation pack's tables: every file of the pack with this suffix but its subtitles (kSubtitleTable). */
inline constexpr std::string_view kTranslationTableSuffix = ".tsv";
/** A pack's spoken lines, at its root: not one of its text tables (common/subtitles.h). */
inline constexpr std::string_view kSubtitleTable = "subtitles.tsv";

/** The most bytes one table may hold, and the most lines a pack may hold. */
///@{
inline constexpr size_t kTranslationTableBytes = 16 * 1024 * 1024;
inline constexpr size_t kTranslationLines = 500000;
///@}

/**
 * Whether `tag` names a language as a pack's manifest may: lower case, two
 * or three letters, then up to three subtags of two to eight letters or
 * digits after hyphens ("fr", "pt-br", "sr-latn").
 */
bool validTranslationLanguage(std::string_view tag);

/** The letters a pack is written in. */
enum class TranslationScript {
    kLatin,
    kCyrillic,
    kGreek,
};

/**
 * The script of a pack in `language` (a tag validTranslationLanguage
 * takes): its script subtag where it has one (`sr-latn`, `qps-cyrl`,
 * `qps-grek`), else the one the language is written in. A language not
 * known to be written in Cyrillic or Greek is taken as Latin.
 */
TranslationScript translationScript(std::string_view language);

/** The code page a game that reads a byte a letter is given a pack in `script` in. */
text::CodePage translationCodePage(TranslationScript script);

/**
 * The code page a game that reads a byte a letter is given a pack in
 * `language` in: its script's, but Windows-1250 for a language written
 * with Central Europe's Latin letters (`cs`, `pl`, `sr-latn`...), and for
 * `qps-ce`, the made-up pack's.
 */
text::CodePage translationCodePage(std::string_view language);

/**
 * The letters a pack in `language` is written in, for messages: its
 * script's name, or "Central European Latin" where translationCodePage
 * is Windows-1250.
 */
const char *translationLettersName(std::string_view language);

/** The script's name, for messages. */
const char *translationScriptName(TranslationScript script);

/** Which of a game's text a line is: its file, the row's key in that file, and the column. */
struct TranslationKey {
    std::string file;   ///< the game's file, as normalizeArchiveName gives it
    std::string key;    ///< what names the row, as the engine's adapter says
    std::string column; ///< the column's heading, or empty where a file has one text per row
    auto operator<=>(const TranslationKey &) const = default;
};

/** One line of a translation pack. */
struct TranslationLine {
    TranslationKey key;
    std::string english;     ///< the game's text the translation was made from
    std::string translation; ///< empty: not translated yet
    std::string table;       ///< the pack's table it's in, for messages
    size_t line = 0;         ///< its line in that table, from 1
    bool operator==(const TranslationLine &) const = default;
};

/**
 * A pack's table: UTF-8 (a byte-order mark allowed), lines ended by LF or
 * CRLF, cells split by tabs. The first line is the headings `file`, `key`,
 * `column`, `english` and `translation`; lines that are empty or start
 * with `#` are skipped. In a cell but the file's, `\t`, `\n` and `\\`
 * stand for a tab, a line end and a backslash. `name` is the table's, for the lines and
 * messages.
 */
Error parseTranslationTable(std::string_view text, std::string_view name, std::vector<TranslationLine> &out);

/** A table's cell, its `\t`, `\n` and `\\` read as a tab, a line end and a backslash. */
Error unescapeTableCell(std::string_view cell, std::string &out);
/** Text as a table's cell, as unescapeTableCell reads it; a CR is left out. */
std::string escapeTableCell(std::string_view text);

/** The lines as parseTranslationTable reads them, headings first. */
std::string formatTranslationTable(const std::vector<TranslationLine> &lines);

/**
 * Every table of a pack, by name, with no key in two lines. The manifest
 * isn't one: the archive leaves it out. Nor are its subtitles; a pack of
 * only subtitles has no lines.
 */
Error readTranslationPack(const Archive &pack, std::vector<TranslationLine> &out);

/** A line of the game's own text that a translation can replace, as the engine's adapter finds it. */
struct TranslatableText {
    TranslationKey key;
    std::string english;
    std::string font; ///< the font it's drawn in, as TranslationFonts names it; empty: not known
};

/** Whether a font draws a code point, by the font's name. */
using TranslationFonts = std::map<std::string, std::function<bool(uint32_t)>>;

/** A pack held up to the game's text: what to show, and what the translator should know. */
struct TranslationCheck {
    /** The translations to show, by key: lines the game has, made from its English. */
    std::map<TranslationKey, std::string> applied;
    std::vector<TranslationKey> untranslated; ///< the game's lines the pack has no translation for
    std::vector<TranslationKey> unknown;      ///< the pack's lines naming text the game doesn't have
    std::vector<TranslationKey> outOfDate;    ///< translated from English the game no longer has
    /** Translated lines with letters their font can't draw, and those letters in order. */
    std::vector<std::pair<TranslationKey, std::u32string>> missingLetters;
};

/** How far a pack is with a game's text, in lines; what the launcher shows beside it. */
struct TranslationProgress {
    size_t lines = 0;          ///< the game's
    size_t translated = 0;     ///< shown
    size_t outOfDate = 0;      ///< shown in English, as the game's English changed
    size_t unknown = 0;        ///< the pack's lines for text the game hasn't got
    size_t missingLetters = 0; ///< shown, with letters their font lacks
    /** Its subtitles (kSubtitleTable), held up to the game's spoken lines where the engine knows them. */
    ///@{
    size_t spoken = 0;    ///< the game's spoken lines; 0 where they aren't known
    size_t subtitled = 0; ///< of them, the pack's up to date: its English the game's, or words where none is on file
    size_t subtitles = 0; ///< the pack's own lines
    ///@}
};

/** The counts of a check of a pack against `lines` of the game's text. */
TranslationProgress translationProgress(const TranslationCheck &check, size_t lines);

/**
 * Holds `pack` up to `game`'s text. A line made from other English than
 * the game's isn't shown, since what it says may have changed (a patch,
 * a mod); the player sees the game's English there until the translator
 * updates it. A line whose letters its font lacks is still shown.
 * @param codePage What the game is given the text in: a letter it lacks
 *     is missing whatever the font, one whose font isn't known too.
 */
TranslationCheck checkTranslation(const std::vector<TranslationLine> &pack, const std::vector<TranslatableText> &game,
                                  const TranslationFonts &fonts = {},
                                  text::CodePage codePage = text::CodePage::kUnicode);

/**
 * A made-up translation of `english`, for trying a game's text, not a
 * language: each Latin letter one of `script`'s, the rest as it is, a
 * printf conversion (`%s`, `%-3d`, `%%`) and a help's mark (`{link 3}`) too, the line between brackets
 * and a third longer with tildes: "[Ëńğłíśh ťëxť~~~]". Latin's letters
 * are accented ones of Western and Central Europe (`ł` among them);
 * Cyrillic's and Greek's are in Windows-1251 and Windows-1253, high
 * bytes and accented letters among them: "[Ёнґлісх~~]". A line shown
 * in English, cut short, or in a letter its font lacks stands out.
 * @param marks What opens and closes the line, for a game that reads
 *     brackets as marks of its own (TranslationAdapter::madeUpMarks).
 */
std::string madeUpTranslation(std::string_view english, TranslationScript script = TranslationScript::kLatin,
                              std::array<std::string_view, 2> marks = {"[", "]"});

/**
 * madeUpTranslation for a pack in `language`: its script's letters, or
 * for one in Windows-1250 (translationCodePage) Central Europe's.
 */
std::string madeUpTranslation(std::string_view english, std::string_view language,
                              std::array<std::string_view, 2> marks);

} // namespace reluva
