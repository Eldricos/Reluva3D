// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_code.h"
#include "common/content_folders.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/detection.h"
#include "common/types.h"
#include "engines/engine.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// A mod profile's folders read over Jinx at the Sphinx's drives (T49):
// C:, the game's folder, and D:, its cd folder, as an import lays them
// out; and patches to Scooby.exe, the one program it runs. See
// docs/engines/scoobydoo/games/jinx/systems/content.md.

namespace reluva::scoobydoo {

/**
 * A start under a mod profile (`target.content`): its mods' folders over
 * the release, the files its scripts write above them (what they print
 * in `log`, the choices the release can't meet in `unmet`), and the
 * patches agreed to for Scooby.exe. Without a profile, the official
 * layers the game is set to play (`target.official`), and no patches.
 */
Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet = nullptr,
                   std::vector<std::string> *log = nullptr);

/** Whether `name` (normalized) is a program a mod may patch (P6.7): Scooby.exe, the only one the game loads. */
bool isProgram(std::string_view name);

/** The patches to Scooby.exe at the top of `release`, reviewed (reviewFolderPatches). */
Error reviewPatches(const ContentSession &session, const std::filesystem::path &release, ContentCodeReview &out);

/** What a mod's script may use (P6.8): never write the program, a patch or a script. */
ContentScriptLimits scriptLimits();

/** Where the game's mods put their files (P6.9d): the resource files at the top and the cd folder, as spelled. */
ContentLayout contentLayout(const std::filesystem::path &release);

/**
 * The files of the game's release, by signature, for telling them from a
 * mod's in a captured copy (MetaEngine::officialFiles); none for another game.
 */
std::vector<FileSignature> officialFiles(std::string_view gameId);
/** The player's own files in the game's folder, never kept in a mod (MetaEngine::secretFiles). */
std::vector<std::string> secretFiles(std::string_view gameId);

} // namespace reluva::scoobydoo
