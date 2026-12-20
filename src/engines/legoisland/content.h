// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Mod profiles for LEGO Island (P7.8b): a mod's folders read over the
// game folder, which the program finds as its install folder and as the
// CD's drive (GameProcess::mapPath), laid out as an import is: the
// install's files, the CD's scripts in lego/Scripts beside lego/data.

#include "common/content_code.h"
#include "common/detection.h"
#include "common/content_folder_layer.h"
#include "common/content_folders.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/content_session.h"
#include "common/types.h"
#include "engines/engine.h"
#include "engines/legoisland/detection.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::legoisland {

/**
 * The folders `session`'s mods are read as, over `release` (the game
 * folder), lowest first (contentFolderLayers).
 */
Error contentLayers(const ContentSession &session, const std::filesystem::path &release,
                    std::vector<ContentFolderLayer> &out, std::vector<std::string> *unmet = nullptr);

/** Whether `name` (normalized) is one of the game's programs a mod may patch (P6.7): ISLE.EXE and LEGO1.DLL. */
bool isProgram(std::string_view name);

/** The patches to the programs at the top of `game`, reviewed (reviewFolderPatches). */
Error reviewPatches(const ContentSession &session, const std::filesystem::path &game, ContentCodeReview &out);

/** What a mod's script may use (P6.8): never write a program, a patch or a script. */
ContentScriptLimits scriptLimits();

/** Where the game's mods put their files (P6.9d): its `lego` folder, spelled as `release` has it. */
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
 * (runContentFolderScripts, kept in the profile's folder), and the patches
 * agreed to for its program. Nothing without a profile. The settings are the engine's options, which every profile
 * shares; the saves are the profile's own, a new one starting with none.
 * @param log Where the scripts' printing goes, if given.
 */
Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet = nullptr,
                   std::vector<std::string> *log = nullptr);

} // namespace reluva::legoisland
