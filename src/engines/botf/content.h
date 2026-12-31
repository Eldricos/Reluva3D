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

// A mod profile's folders read over Birth of the Federation's (T56):
// Reluva is its program, finding each file by name in the game's folder
// (GameFiles) and each of stbof.res's by name in the archive, so a mod's
// folders are searched first, and a file of stbof.res loose at a mod's
// top is read in place of the archive's. See
// docs/engines/botf/systems/content.md.

namespace reluva::botf {

/**
 * The folders a target plays with over its own (GameFiles): without a
 * profile (`target.content`), its official layers' (`target.official`);
 * else the profile's, its mods' over them, with its scripts' files above
 * their mods', what they print in `log` and the choices the release can't
 * meet in `unmet`.
 */
Error startContent(const GameTarget &target, std::vector<ContentFolderLayer> &layers,
                   std::vector<std::string> *unmet = nullptr, std::vector<std::string> *log = nullptr);

/** What a mod's script may use (P6.8): no program of the game's runs, so never a script of its own. */
ContentScriptLimits scriptLimits();

/**
 * Where the game's mods put their files (P6.9d): at the game's top, its
 * own files and those of stbof.res by their kinds, and the language
 * folders the CD's movies are in.
 */
ContentLayout contentLayout(const std::filesystem::path &release);

/**
 * The files of the game's release, by signature, for telling them from a
 * mod's in a captured copy (MetaEngine::officialFiles); none for another game.
 */
std::vector<FileSignature> officialFiles(std::string_view gameId);
/** The player's own files in the game's folder, never kept in a mod (MetaEngine::secretFiles). */
std::vector<std::string> secretFiles(std::string_view gameId);

} // namespace reluva::botf
