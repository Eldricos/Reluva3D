// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/help_translation.h"
#include "common/translation.h"
#include "common/translation_files.h"

#include "common/archive.h"
#include "common/content_session.h"
#include "common/text.h"
#include "common/types.h"
#include "graphics/font.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A translation pack (common/translation.h) over Ultimate Yahtzee's text
// (T30): the English edition's program's string tables, menus, dialogs
// and combo boxes' lines (DLGINIT), and MFC40.DLL's strings. The pack is a
// language beside the game's own three: its resources are written again
// and the program run in the pack's code page, drawn by Reluva in its own
// font with the letters it lacks built or made of the pack's font.ttf.
// See docs/common/translation.md.

namespace reluva::yahtzee {

/** The name the game's text gives its one font, Reluva's own (TranslatableText::font). */
inline constexpr std::string_view kTranslationFont = "reluva";

/** The programs a pack's text is in, by their names from the game's folder, as the adapter's files name them. */
inline constexpr std::string_view kProgram = "yahtzee.exe";
inline constexpr std::string_view kMfc = "dlls/win95/mfc40.dll";

/** The English edition's help, its words for a pack among the adapter's files (kHelpTextFile). */
inline constexpr std::string_view kHelp = "yahtzee.hlp";
inline constexpr std::string_view kHelpContents = "yahtzee.cnt";
/** The help's title, and the lines it shows when a page can't be printed or a picture drawn. */
inline constexpr std::array<std::string_view, 3> kHelpText = {"Yahtzee Help", "Check that the save folder is writable.",
                                                              "Illustration unavailable."};

/** Reluva's own lines for the game, reluva.txt's (common/own_text.h): the Save and Load dialog's, the help's. */
std::vector<std::string_view> ownLines();

/** The adapter for Ultimate Yahtzee's text (common/translation_files.h). */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/** The English edition's programs in the game's folder `game` (the one with YAHTZEE.EXE), for the adapter. */
std::unique_ptr<Archive> programFiles(const std::filesystem::path &game);

/** The programs a translation is shown in, and how. */
struct TranslatedPrograms {
    /** The programs with the pack's text, by their names from the game's folder (kProgram, kMfc). */
    std::map<std::string, std::vector<uint8_t>, std::less<>> images;
    /** The code page their text is drawn in. */
    text::CodePage codePage = text::CodePage::kWindows1252;
    /** What Reluva's font needs for it (font::translationLetters, of its font.ttf where it has one). */
    font::ExtraLetters letters;
    /** Reluva's own lines (ownLines) the pack has words for, by their English, in UTF-8. */
    std::map<std::string, std::string, std::less<>> own;
    /** The help's words (common/help_translation.h), in UTF-8. */
    HelpWords help;
};

/**
 * A translation over the English edition's programs in `game`: the
 * session's (applyTranslation), else the pack in the folder `pack`, where
 * not empty; what it shows is told in `log`. `out` is left empty without
 * one.
 */
Error translatePrograms(const std::filesystem::path &game, const ContentSession *session,
                        const std::filesystem::path &pack, std::vector<std::string> &log, TranslatedPrograms &out);

} // namespace reluva::yahtzee
