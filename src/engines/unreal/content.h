// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Mod profiles for the Unreal engine's games (P7.7): a mod's folders read
// over the game's folder, by the names the game finds its files by
// (formats/game_files.h).

#include "common/content_folder_layer.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/types.h"
#include "engines/engine.h"
#include "engines/unreal/games.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::unreal {

/**
 * Where a game's mods put their files (P6.9d): the folders at the top of
 * `gameDir` its .ini's search paths name (System, Maps, Textures...),
 * and those it reads its text, music and movies from (int, mp3,
 * Movies), spelled as the game's folder has them.
 */
ContentLayout contentLayout(const GameInfo &game, const std::filesystem::path &gameDir);

/** What a mod's script may use (P6.8): no program of the game's runs, so anything but another script. */
ContentScriptLimits scriptLimits();

/**
 * A start under a mod profile (`target.content`): the folders read over
 * the game's (contentFolderLayers), its scripts' files placed among them
 * (runContentFolderScripts, kept in the profile's folder), and the
 * profile's settings started as the game's: the Config folder's files
 * played without a profile, copied where the profile has none of its
 * own. Nothing without a profile.
 * @param unmet Where the choices not met are told, if given.
 * @param log Where the scripts' printing goes, if given.
 */
Error startContent(const GameTarget &target, const GameInfo &game, std::vector<ContentFolderLayer> &layers,
                   std::vector<std::string> *unmet = nullptr, std::vector<std::string> *log = nullptr);

} // namespace reluva::unreal
