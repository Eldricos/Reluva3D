// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Mod profiles for Ultimate Yahtzee (P7.8a): a mod's folders read over
// the game's drives, C: the game and D: the disc, by the names an import
// gives them: the disc at the top, the game in its YAHTZEE folder.

#include "common/content_code.h"
#include "common/content_folder_layer.h"
#include "common/content_folders.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/content_session.h"
#include "common/types.h"
#include "engines/engine.h"

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::yahtzee {

/** The game's folder in `dir`: its YAHTZEE folder if that has an edition's program, else `dir`. */
std::filesystem::path gameFolder(const std::filesystem::path &dir);
/** The disc's folder for a game folder: the one holding YAHTZEE.ID, the game's parent or itself; else empty. */
std::filesystem::path discFolder(const std::filesystem::path &game);

/**
 * A release's files (MetaEngine::officialFiles), every edition's, as all
 * three are one game: named as an import of the disc holds them, and
 * the game's folder's again as an install holds them.
 */
std::vector<FileSignature> officialFiles(std::string_view gameId);

/**
 * The folders `session`'s mods are read as, over `release` (a target's
 * folder: the disc's files and the game's YAHTZEE folder, or the game's
 * alone), lowest first (contentFolderLayers).
 */
Error contentLayers(const ContentSession &session, const std::filesystem::path &release,
                    std::vector<ContentFolderLayer> &out, std::vector<std::string> *unmet = nullptr);

/**
 * `layers` as a drive whose root is `root`, a folder in `release`, reads
 * them: each one's folder of that path, with the names it hides there.
 * None if `root` isn't in `release`; the drive is the release's top
 * itself, they are as they are.
 */
std::vector<ContentFolderLayer> driveLayers(const std::vector<ContentFolderLayer> &layers,
                                            const std::filesystem::path &release, const std::filesystem::path &root);

/** The folders below the game's top its DLLs are loaded from: RenderWare's and its drivers, and the C runtime's. */
inline constexpr std::array<std::string_view, 2> kProgramFolders = {"DLLS/RWWIN", "DLLS/WIN95"};

/**
 * Whether `name` (normalized) is one of the game's programs a mod may
 * patch (P6.7): an edition's, the Miles and Smacker DLLs beside it, and
 * those in kProgramFolders, by their own names.
 */
bool isProgram(std::string_view name);

/**
 * The patches to the programs at the top of `game` (gameFolder) and in
 * its kProgramFolders, reviewed (reviewFolderPatches).
 */
Error reviewPatches(const ContentSession &session, const std::filesystem::path &game, ContentCodeReview &out);

/** What a mod's script may use (P6.8): never write a program, a patch or a script. */
ContentScriptLimits scriptLimits();

/**
 * Where the game's mods put their files (P6.9d), from `release`'s top:
 * the game's YAHTZEE folder and the disc's movies; or, for a game folder
 * alone, its folders and the help and music at its top.
 */
ContentLayout contentLayout(const std::filesystem::path &release);

/**
 * A start under a mod profile (`target.content`): the folders read over
 * the release (contentLayers), its scripts' files placed among them
 * (runContentFolderScripts, kept in the profile's folder), and the
 * profile's settings started as the game's: the files of `WINDOWS` (its
 * .INI) in the save folder played without a profile, each copied where
 * the profile has none of its own; and the patches agreed to for its
 * program. Nothing without a profile.
 * @param log Where the scripts' printing goes, if given.
 */
Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet = nullptr,
                   std::vector<std::string> *log = nullptr);

} // namespace reluva::yahtzee
