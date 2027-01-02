// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/translation.h"
#include "common/translation_files.h"

#include "common/archive.h"
#include "common/content_session.h"
#include "common/types.h"
#include "engines/age/formats/lang.h"
#include "graphics/font.h"
#include "graphics/help_viewer.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A translation pack (common/translation.h) over Midtown Madness 2's text
// (T28): mmlang.dll's strings, the cities' and races' names in
// tune/<city>.cinfo, the cars' names and colours in tune/<car>.info, and
// (T42) what a race opens in race/<city>/<city>_rewards.csv and Reluva's
// own lines in reluva.txt (own_text.h).
// The game is Reluva's drawing, by code point, so a pack's text goes to it
// as Unicode, in Reluva's own font with the letters it lacks built or made
// of the pack's font.ttf. See docs/common/translation.md.

namespace reluva::age {

/** The name the game's text gives its one font, Reluva's own (TranslatableText::font). */
inline constexpr std::string_view kTranslationFont = "reluva";

/** How many letters a row of what a race opened takes on the results screen, wrapped at spaces, never cut. */
inline constexpr size_t kUnlockLetters = 44;
/** How many of those rows fit below its top, at 404, 13 pixels apart, above the screen's foot at 480. */
inline constexpr size_t kUnlockRows = 6;
/** How many letters of a race's name the records' and stats' table shows; the rest is cut. */
inline constexpr size_t kRaceNameLetters = 24;
/** How many letters of a car's name the lobby's players list shows with teams, and without; the rest is cut. */
///@{
inline constexpr size_t kLobbyCarLetters = 19;
inline constexpr size_t kLobbyCarLettersNoTeams = 29;
///@}
/** How many letters of a team's name (mmlang.dll's 122 to 125) the lobby's players list shows; the rest is cut. */
inline constexpr size_t kLobbyTeamLetters = 9;

/**
 * Whether one of mmlang.dll's strings names a font rather than saying
 * something: a name, then four numbers ("Gill Sans MT, 10, 16, 0, 400").
 */
bool fontSpecification(std::string_view text);

/** The adapter for Midtown Madness 2's text (common/translation_files.h). */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The install's files (mountGame), with the folders `over` read over them
 * in order, each as a mod's (openGameFolder): for the adapter's text.
 */
Error releaseFiles(const std::filesystem::path &install, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

/**
 * A translation over `files`: the session's (applyTranslation), else the
 * pack in the folder `pack`, where not empty; what it shows is told in
 * `log`. `letters` is given what Reluva's font needs for it
 * (font::translationLetters, of its font.ttf where it has one); left empty
 * without a pack.
 */
Error translateFiles(SearchSet &files, const ContentSession *session, const std::filesystem::path &pack,
                     std::vector<std::string> &log, font::ExtraLetters &letters);

/**
 * The game's help (MM2HELP.HLP) in `help`, with a translation's words
 * where `files` has them (translateFiles), and the viewer's own as
 * `strings` has them; `strings` must outlast `help`.
 */
Error loadHelp(HelpViewer &help, const SearchSet &files, const GameStrings &strings);

} // namespace reluva::age
