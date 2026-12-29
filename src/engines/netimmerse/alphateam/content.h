// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Mod profiles for LEGO Alpha Team (P7.8b): a mod's folders read over the
// game folder, which the program finds as its install folder
// (GameProcess), and its .pac archives rebuilt from members a mod gives,
// as its own DLL reads only whole archives.

#include "common/content_code.h"
#include "common/detection.h"
#include "common/content_folder_layer.h"
#include "common/content_folders.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/content_session.h"
#include "common/types.h"
#include "engines/engine.h"

#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::netimmerse::alphateam {

/** The game's ID, as detection gives it. */
inline constexpr const char *kGameId = "legoalphateam";

/**
 * Whether `name` (normalized) is code the game runs, which only the game
 * folder may give: a program, a DLL, and `bhvr.pac`, whose DLLs the game's
 * own loader runs from the archive.
 */
bool isCode(std::string_view name);

/**
 * The members of the release's archives at its top (never `Bhvr.pac`'s),
 * normalized: names the game opens loose at its top before the archives.
 */
std::set<std::string> releaseMembers(const std::filesystem::path &release);

/**
 * The folders `session`'s mods are read as, over `release` (the game
 * folder), lowest first (contentFolderLayers). A choice may name an
 * archive's member, `etc.pac/<member>`.
 */
Error contentLayers(const ContentSession &session, const std::filesystem::path &release,
                    std::vector<ContentFolderLayer> &out, std::vector<std::string> *unmet = nullptr);

/**
 * The release's archives the layers change members of, rebuilt: a
 * layer's folder at the top named as one of the release's archives
 * (`Etc.pac/`) holds files that replace or join its members, and a file
 * at a layer's top named as one of its members replaces it. Each is
 * built from the highest whole one (a layer's, else the release's) and
 * the member folders and loose members above it, in order
 * (generateContentContainer), a member keeping the release's date, and
 * kept under `cache`. Never
 * `Bhvr.pac` (isCode). `out` gets one folder per archive, to read over
 * every layer; unchanged on failure.
 */
Error generatedLayers(const std::filesystem::path &release, const std::vector<ContentFolderLayer> &layers,
                      const std::filesystem::path &cache, std::vector<ContentFolderLayer> &out);

/**
 * The patches to the game's programs (P6.7), reviewed: `LEGOATeam.exe`
 * and the DLLs at the top of `game`, which the host loads itself, and the
 * behaviours in `Bhvr.pac` by their names there, which the game's loader
 * maps (GameProcess).
 */
Error reviewPatches(const ContentSession &session, const std::filesystem::path &game, ContentCodeReview &out);

/** What a mod's script may use (P6.8): never write code (isCode), a patch or a script. */
ContentScriptLimits scriptLimits();

/**
 * Where the game's mods put their files (P6.9d): its archives at the top,
 * whole or as folders of members, spelled as `release` has them, or their
 * members loose at the top, which the game reads first; never `Bhvr.pac`.
 */
ContentLayout contentLayout(const std::filesystem::path &release);

/**
 * The files of the game's release, by signature, for telling them from a
 * mod's in a captured copy (MetaEngine::officialFiles); none for another game.
 */
std::vector<FileSignature> officialFiles(std::string_view gameId);
/** The player's own files in the game's folder, never kept in a mod (MetaEngine::secretFiles). */
std::vector<std::string> secretFiles(std::string_view gameId);

/**
 * A start under a mod profile (`target.content`): the folders read over
 * the game (contentLayers), its scripts' files placed among them
 * (runContentFolderScripts), then the archives rebuilt over them
 * (generatedLayers), all kept in the profile's folder; and the patches
 * agreed to for its program. Nothing without a profile. The profile's settings and progress (`Game.txt`) are its own,
 * a new one starting with none.
 * @param log Where the scripts' printing goes, if given.
 */
Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet = nullptr,
                   std::vector<std::string> *log = nullptr);

} // namespace reluva::netimmerse::alphateam
