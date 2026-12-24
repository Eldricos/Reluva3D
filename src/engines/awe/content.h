// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/content_session.h"
#include "common/content_set_scripts.h"
#include "common/detection.h"
#include "common/types.h"
#include "engines/engine.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A mod profile's folders read over an AWE game's files (P7.8c): both
// games are Reluva's programs, reading everything through one archive, so
// the layers go over that archive. See docs/common/content-system.md.

namespace reluva::awe {

struct GameInfo;

/** The file the options menu keeps its settings in, in the save folder. */
inline constexpr const char *kOptionsFile = "options.ini";

/**
 * The release as `game` opens it, with the folders `over` it, the later
 * above, read as the official layers are (an add-on kept apart).
 */
Error openFilesUnder(const GameInfo *game, const std::filesystem::path &release,
                     const std::vector<std::filesystem::path> &over, std::unique_ptr<Archive> &out);

/**
 * The game's files under `session`'s mods: the release as `game` opens
 * it, with each mod's folder over it, the later above, read as the game
 * reads its install (GameInfo::layerFiles), and the files `scripts` wrote
 * just above their mods'. The profile's choices of a file are applied;
 * those the release can't meet go in `unmet`.
 */
Error openContentFiles(const GameInfo *game, const std::filesystem::path &release, const ContentSession &session,
                       const ContentScriptFolders &scripts, std::unique_ptr<Archive> &out,
                       std::vector<std::string> *unmet = nullptr);

/**
 * Run the scripts the player let `session`'s mods run (P6.8), each over
 * the game's files under the mods up to its own, earlier scripts' files
 * included; their files' folders go in `out` for openContentFiles.
 */
Error runContentScripts(const GameInfo *game, const std::filesystem::path &release, const ContentSession &session,
                        const ContentFolderScripts &run, ContentScriptFolders &out, std::vector<std::string> &log);

/**
 * The files a target plays with: the release's (openGameFiles) with the
 * official layers its entry plays (GameTarget::official), or under
 * a profile (`target.content`) its scripts run, then the layers over the
 * release, what they print and the choices left unmet told in `log`.
 * A profile's first start takes the game's own options (kOptionsFile);
 * its saved games are its own, a new one starting with none.
 */
Error openTargetFiles(const GameInfo *game, const GameTarget &target, std::unique_ptr<Archive> &out,
                      std::vector<std::string> *log = nullptr);

/** What a mod's script may use (P6.8): no program of the game's runs, so never a script of its own. */
ContentScriptLimits scriptLimits();

/** Where the game's mods put their files (P6.9d): the release's folders at its top, as it spells them. */
ContentLayout contentLayout(const std::string &title, const std::filesystem::path &release);

/**
 * The files of the game's releases, by signature, for telling them from a
 * mod's in a captured copy (MetaEngine::officialFiles); none for a game
 * whose releases haven't been listed.
 */
std::vector<FileSignature> officialFiles(std::string_view gameId);

} // namespace reluva::awe
