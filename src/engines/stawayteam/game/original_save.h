// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/campaign.h"
#include "engines/stawayteam/game/team.h"

#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::stawayteam {

/**
 * What a game saved by the original program holds beyond its description
 * (docs/engines/stawayteam/systems/menus.md#the-originals-saves): its
 * maps as they stood, the one shown, and the game's CStarTrekSaveData.
 */
struct OriginalGame {
    std::vector<std::shared_ptr<const TextObject>> maps; // each a CLayerSaveData, as a map's .zax holds one
    int shownMap = -1;                                   // of maps; -1 if none is
    std::shared_ptr<const TextObject> data;              // CStarTrekSaveData
};

/**
 * Reads the description `dsc` of one of the original's saves, and the
 * picture beside it, as a save the load screen lists: its campaign holds
 * the mission alone, the rest being in the game (readOriginalGame).
 */
Error readOriginalSave(const std::filesystem::path &dsc, SaveGame &out);

/** The original's saves in `folder` (its `*.DSC`), newest first. */
std::vector<std::pair<std::filesystem::path, SaveGame>> listOriginalSaves(const std::filesystem::path &folder);

/** Reads the `.sav` beside the description `dsc`. */
Error readOriginalGame(const std::filesystem::path &dsc, OriginalGame &out);

/**
 * The campaign as saved: the mission, the score, and the items found,
 * `items` being the item definitions' names in the program's order
 * (itemOrder);
 * `save` gives the times.
 */
Campaign originalCampaign(const OriginalGame &game, const SaveGame &save, const std::vector<std::string> &items);

/**
 * The team as saved: the saved roster's officers the team names, each
 * matched by name to one of `roster` for what isn't saved, with their
 * saved items and attributes.
 */
std::vector<TeamMember> originalTeam(const OriginalGame &game, const std::vector<TeamMember> &roster);

/**
 * The officers the player had chosen, as the Object IDs of their parts on
 * the maps, in the order of their Handles: the first player's Selected
 * List (`Net Player Info`).
 */
std::vector<std::string> originalChosen(const OriginalGame &game);

/** The mission a save's mission choice names ("Mission 03/Mission 03"), or 0. */
int originalMission(const std::string &choice);

} // namespace reluva::stawayteam
