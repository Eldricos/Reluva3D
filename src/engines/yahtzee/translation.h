// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/translation.h"
#include "common/translation_files.h"

#include "common/archive.h"
#include "common/content_session.h"
#include "common/text.h"
#include "common/types.h"
#include "graphics/font.h"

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
