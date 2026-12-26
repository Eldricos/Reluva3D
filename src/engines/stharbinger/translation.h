// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Harbinger's text for a translation pack (T13): the conversations' reply
// labels by dialogue and choice, the game menu's lines and the credits by
// their English, Reluva's own lines; and a pack's fonts in the game's. See
// docs/common/translation.md#harbinger.

#include "common/archive.h"
#include "common/translation_files.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {
class ContentSession;
}

namespace reluva::stharbinger {

class Resources;

/** Where the menu's lines and the credits are drawn, as a translation reads them: Reluva's names. */
///@{
inline constexpr const char *kMenuTextFile = "TEXT/MENU.TXT";
inline constexpr const char *kCreditsTextFile = "TEXT/CREDITS.TXT";
inline constexpr const char *kOwnTextFile = "TEXT/RELUVA.TXT";
///@}

/** han.fnt's glyphs that are other shapes: blanks, underlined letters, marks. */
inline constexpr std::string_view kCreditsOtherShapes = "@^_`{|}~";

/** The game menu's lines, as DEEP.EXE has them (its data, 0x52AC5 on), less the spaces it centres them with. */
///@{
inline constexpr const char *kNewGameText = "Start a new game?";
inline constexpr const char *kLoadGameText = "Load this saved game?";
inline constexpr const char *kDeleteGameText = "Delete saved game?";
inline constexpr const char *kNameSaveText = "Type a name for your saved game!!!";
///@}
/** The autosaves' names, written into the saved game (Game::autosave). */
///@{
inline constexpr const char *kHoloSaveText = "Holosuite Simulation: Citadel Run";
inline constexpr const char *kAdr2SaveText = "Drones attack Deep Space Nine";
inline constexpr const char *kPlanSaveText = "Kira and Bannik descend upon the Citadel";
inline constexpr const char *kCannSaveText = "Harbinger menaces Deep Space Nine";
inline constexpr const char *kDefiSaveText = "Nemesis assails Deep Space Nine";
///@}
/** Reluva's own lines, where it shows the menu otherwise than the game. */
///@{
inline constexpr const char *kQuitText = "Quit the game?";
inline constexpr const char *kYesNoText = "Right button: yes     Left button: no";
///@}

/**
 * A conversation's line as a subtitle's sound (SubtitleLine::sound): its
 * dialogue's name and the line's number in it, `com010/4`, as the line's
 * voice is played by (Resources::loadSpeech).
 */
std::string subtitleSound(int dialogue, int line);

/** The longest reply label shown, in bytes: the game cuts the rest (Game::layoutMenu). */
inline constexpr size_t kLabelBytes = 24;

/** What the Harbinger engine knows of its text, for a translation. */
std::shared_ptr<const TranslationAdapter> translationAdapter();

/**
 * The files of `resources` a translation reads: each dialogue's reply
 * labels (CCR.ALL's entry, as ccr.all/<dialogue>), its lines and their
 * clips' names (CCQ.ALL's and CCF.ALL's, as ccq.all/ and ccf.all/<dialogue>),
 * the menu's lines, the
 * credits and Reluva's own as text files of their English, a line each,
 * and the fonts. `resources` must outlive it.
 */
std::unique_ptr<Archive> textFiles(const Resources &resources);

/**
 * The game in `paths` (its CDs or install), each folder of `over` above it
 * as a mod's layer (the lowest first), as textFiles has them: for the
 * translator's tools.
 */
Error releaseFiles(const std::vector<std::string> &paths, const std::vector<std::filesystem::path> &over,
                   std::unique_ptr<Archive> &out);

/**
 * The session's translation, or else the pack in `packFolder` (where not
 * empty), over `resources`: the files it changes (CCR.ALL and CCR.LST,
 * the text files, a pack's fonts) written into `folder`, emptied first,
 * and read over the rest (Resources::addTopFolder). Without a translation
 * nothing is done; what it shows, and what it can't, is told in `log`, and
 * what the fonts need for its text kept in `resources` (useLettering).
 */
Error translateFiles(Resources &resources, const ContentSession *session, const std::filesystem::path &packFolder,
                     const std::filesystem::path &folder, std::vector<std::string> *log = nullptr);

/**
 * The lines of a translated text file (kMenuTextFile ...): each line's
 * English, a tab, and what's shown in its place, by the English.
 */
void readShownLines(std::string_view file, std::map<std::string, std::string> &out);

} // namespace reluva::stharbinger
