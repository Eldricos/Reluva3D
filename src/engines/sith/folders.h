// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_folder_layer.h"
#include "common/content_session.h"
#include "common/text.h"
#include "engines/sith/games.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::sith {

/**
 * Which of `game`'s CDs `dir` is, or a copy of: 1 or 2, by its
 * `GAMEDATA/RESOURCE/JK_.CD`; 0 when it's none of them.
 */
int cdNumber(const GameInfo &game, const std::filesystem::path &dir);

/** The same, from the marker's bytes (all of them: 4 to be one). */
int cdNumber(const GameInfo &game, const std::vector<uint8_t> &mark);

/**
 * Where the game's files are: the install, and each CD's files where
 * they were found (empty when not). The install doesn't hold the CDs'
 * cut scenes.
 */
struct GameFolders {
    /** The game whose program is in the install; Jedi Knight's where none is. */
    const GameInfo *game = nullptr;
    std::filesystem::path install;
    std::array<std::filesystem::path, kCdCount> cds;
    // How each CD was found, for messages.
    std::array<std::string, kCdCount> cdSources;
    /** A mod profile's folders, read over the install as drive C (sith::startContent). */
    std::vector<ContentFolderLayer> layers = {};
    /** The patches the player agreed to, applied to the programs as they load (P6.7). */
    std::vector<ContentApprovedPatch> patches = {};
    /** A translation's code page, which typed letters are given in (Win32Process::typedCodePage). */
    std::optional<text::CodePage> typedCodePage = std::nullopt;
};

/**
 * Each CD's folder for an install, the first of:
 * - the target's `cd1path` or `cd2path` setting (relative to the install if
 *   not absolute); when it's set but isn't that CD, that CD isn't used at
 *   all;
 * - the install itself, or a folder in it (where *Import Game...* puts
 *   them: `cd1`, `cd2`);
 * - a folder beside the install.
 */
GameFolders findFolders(const std::filesystem::path &install, const std::map<std::string, std::string> &settings);

/**
 * Why the game in `folders` can't be played to its end as it is: a copy
 * of a CD it asks for as it runs wasn't found (Jedi Knight's CD 1 or 2;
 * Mysteries of the Sith's own, or Jedi Knight's CD 2, which it asks for
 * once). A sentence for the player; empty when every CD it needs is there.
 */
std::string missingDiscs(const GameFolders &folders);

/**
 * What the game in `folders` plays without: the music, when a copy of a CD
 * whose audio tracks it plays has none (no cue sheet with audio tracks,
 * nor tracks ripped as `trackNN`). A sentence for the player; empty when
 * nothing is missing, or no copy was found (missingDiscs says so).
 */
std::string missingMusic(const GameFolders &folders);

/** A cut scene on one of the CDs. */
struct CutScene {
    /** Its file's name, as on the CD ("23A.SMK", "S1L1ECS.SAN"). */
    std::string name;
    /** Which CD it's on: 1 or 2. */
    int cd = 0;
    std::filesystem::path path;
};

/**
 * Every cut scene (Jedi Knight's .smk, Mysteries of the Sith's .san) in the
 * CDs' GAMEDATA/RESOURCE/VIDEO folders, CD 1's
 * then CD 2's, each sorted by name.
 */
std::vector<CutScene> findCutScenes(const GameFolders &folders);

} // namespace reluva::sith
