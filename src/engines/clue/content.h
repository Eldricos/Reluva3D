// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_folder_layer.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/detection.h"
#include "common/types.h"
#include "engines/engine.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// A mod profile's folders read over Clue's (P7.8d): Reluva is its program,
// finding each file by name in the game's folders (GameData), so a mod's
// folders are searched first. See docs/common/content-system.md.

namespace reluva::clue {

/** The launcher's option for network play with only the same files. */
inline constexpr const char *kSameFilesOption = "same_files";
/** The file the game's preferences are kept in, in the save folder. */
inline constexpr const char *kPreferencesFile = "preferences.ini";

/**
 * The folders a target plays with over its own (GameData::open's layers):
 * none without a profile (`target.content`); else its mods', with its
 * scripts' files above their mods', what they print in `log` and the
 * choices the release can't meet in `unmet`. A profile's first start
 * takes the game's preferences (kPreferencesFile); its saved games are its
 * own, a new one starting with none.
 */
Error startContent(const GameTarget &target, std::vector<ContentFolderLayer> &layers,
                   std::vector<std::string> *unmet = nullptr, std::vector<std::string> *log = nullptr);

/**
 * What the target plays, for comparing in network play (P6.3): the
 * profile's mods, choices and code, or without one the release alone;
 * empty, and said, if it can't be worked out.
 */
std::string contentFingerprint(const GameTarget &target);

/** What a mod's script may use (P6.8): no program of the game's runs, so never a script of its own. */
ContentScriptLimits scriptLimits();

/** Where the game's mods put their files (P6.9d): the release's folders at its top, as it spells them. */
ContentLayout contentLayout(const std::string &title, const std::filesystem::path &release);

/**
 * The files of the game's releases, by signature, for telling them from a
 * mod's in a captured copy (MetaEngine::officialFiles); none for another game.
 */
std::vector<FileSignature> officialFiles(std::string_view gameId);
/** The player's own files in the game's folder, never kept in a mod (MetaEngine::secretFiles). */
std::vector<std::string> secretFiles(std::string_view gameId);

} // namespace reluva::clue
