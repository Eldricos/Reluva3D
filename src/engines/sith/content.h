// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_code.h"
#include "common/content_folder_layer.h"
#include "common/content_folders.h"
#include "common/content_layout.h"
#include "common/content_script.h"
#include "common/content_session.h"
#include "common/types.h"
#include "engines/engine.h"
#include "engines/sith/games.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::sith {

/**
 * Whether `folder`, an install or a mod's folder as the game reads it,
 * has `name` (normalized) as a member of one of its `Resource` or
 * `Episode` archives: the game finds a name there when no loose file
 * has it, `resource/` before the name or not
 * (docs/engines/sith/games/jk/formats/gob.md).
 */
bool archivesHave(const std::filesystem::path &folder, std::string_view name);

/**
 * The folders `session`'s mods are read as, over `install`, lowest first
 * (contentFolderLayers): drive C as the game sees it. A choice of the
 * release's file is met by the install's loose file or its archives'
 * member (archivesHave).
 */
Error contentLayers(const ContentSession &session, const GameInfo &game, const std::filesystem::path &install,
                    std::vector<ContentFolderLayer> &out, std::vector<std::string> *unmet = nullptr);

/**
 * Whether `name` (normalized) is one of `game`'s programs a mod may
 * patch (P6.7): its own, and the Smacker DLL it loads beside it.
 */
bool isProgram(const GameInfo &game, std::string_view name);

/** The patches to `game`'s programs at the top of `install`, reviewed (reviewFolderPatches). */
Error reviewPatches(const ContentSession &session, const GameInfo &game, const std::filesystem::path &install,
                    ContentCodeReview &out);

/** What a mod's script may use (P6.8): never write a program, a patch or a script. */
ContentScriptLimits scriptLimits();

/**
 * Where the games' mods put their files (P6.9d): under the install's
 * `Episode` and `Resource`, as the game opens their archives and finds
 * loose files there.
 */
ContentLayout contentLayout(const GameInfo &game);

/**
 * A start under a mod profile (`target.content`): the folders read over
 * the install (contentLayers), its scripts' files placed among them
 * (runContentFolderScripts, kept under the profile's folder), and the
 * profile's settings started as the game's: its `registry.txt`, copied
 * from the save folder played without a profile where the profile has
 * none of its own; and the patches agreed to for its programs. Nothing
 * without a profile.
 */
Error startContent(const GameTarget &target, ContentFolderStart &out, std::vector<std::string> *unmet = nullptr);

} // namespace reluva::sith
