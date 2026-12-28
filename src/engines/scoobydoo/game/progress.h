// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/saves.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/game/scene_player.h"
#include "engines/scoobydoo/game/screens.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/**
 * Sets up a new mystery at the level in `game`'s variable 3, as choosing
 * a level does (0x4013e0): the flagstones the level takes away and the
 * one marked, the culprit, the five clues the gang will find and the
 * treasure's, and the Snacks the pyramid and the Sphinx take
 * (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Clues and the
 * finale).
 * @param clues The board's, as readSuspectsAndClues() gives them.
 * @param culprit The culprit `Scooby.ini` names, 0 to 4; without one, drawn.
 * @param seed The draws, the same each time for the same seed.
 */
void setUpMystery(ScenePlayer &game, const std::vector<Clue> &clues, std::optional<uint32_t> culprit, uint32_t seed);

/**
 * `game`'s state as a save holds it, for the player `name`, with the
 * places in `seen` as its scenes seen. The Sphinx door's groups drawn
 * are named by their entries, as the level's puzzle in `scripts` has them.
 */
Error saveGame(const ScriptFile &scripts, const ScenePlayer &game, const std::string &name,
               const std::set<uint32_t> &seen, SavedGame &out);

/** Puts the state `save` holds into `game`, in place of its own, and its scenes seen into `seen`. */
Error loadGame(const ScriptFile &scripts, const SavedGame &save, ScenePlayer &game, std::set<uint32_t> &seen);

/**
 * The folder the game keeps its players' saves in, in My Documents
 * (0x4a2abc, at 0x403f80), under the folder that is its drive C.
 */
std::filesystem::path saveFolder(const std::filesystem::path &driveC);

/** The players with a save in `folder` that reads, by name, as the Sign In screen lists them. */
std::vector<SavedPlayer> savedPlayers(const std::filesystem::path &folder);

/** Player `name`'s save in `folder`. */
std::filesystem::path savePath(const std::filesystem::path &folder, const std::string &name);

} // namespace reluva::scoobydoo
