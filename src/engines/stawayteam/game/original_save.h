// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/objectives.h"
#include "engines/stawayteam/game/campaign.h"
#include "engines/stawayteam/game/team.h"

#include <cstdint>
#include <filesystem>
#include <map>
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

/**
 * The Object IDs of the objects a save writes: each new, none of them one
 * the objects it's told of already have, written as the program writes
 * its own ("0x0A3FA02C").
 */
class ObjectIds {
public:
    /** Keeps clear of the IDs `o` and what it holds have. */
    void avoid(const TextObject &o);
    /** A new ID. */
    std::string next();
    /** `o`'s ID, given it one first, as its first field, if it has none. */
    std::string of(TextObject &o);
    /** A reference to `o`, as a saved game's fields write one: "0x0A3FA02C (CEntityBase)". */
    std::string ref(TextObject &o);

private:
    uint32_t _next = 0x01000000;
};

/**
 * One of the original program's saves as Reluva writes it
 * (writeOriginalGame): the maps as they stand and the game's data, made
 * with the same ObjectIds so that they refer to each other.
 */
struct OriginalSaveOut {
    std::string description; // Mission Desc: the name it's listed by
    std::string mission;     // "Mission 03/Mission 03"
    std::string missionName;
    float missionTime = 0.0f;
    double clock = 0.0;                            // Simulation Time: the game's, over every mission
    std::vector<std::unique_ptr<TextObject>> maps; // each a CLayerSaveData
    int shownMap = 0;
    std::string holderId;             // the CLayerHolder's Object ID
    std::string playersId;            // the CPlayerListHolder's
    std::vector<std::string> players; // references to the team's parts, as the CPlayerListHolder's Player
    std::unique_ptr<TextObject> data; // the CStarTrekSaveData
    image::Image picture;             // the map shown
};

/**
 * Writes `save` as the original program writes one: `dsc`, and the `.sav`
 * and `.frm16` beside it.
 */
Error writeOriginalGame(const std::filesystem::path &dsc, OriginalSaveOut &save);

/** A new save's description in `folder`, as the program names them: the first `SaveGameNN.DSC` not there, from 01. */
std::filesystem::path freeOriginalSavePath(const std::filesystem::path &folder);

/**
 * A chosen officer's selection ring as the program keeps one: a part of
 * its own on the map, held by the game data's Temporary Entity Manager at
 * the officer's Handle.
 */
struct OriginalRing {
    std::string member; // the officer's team member id
    std::string id;     // the manager's CTemporaryEntity's Object ID
    std::string part;   // a reference to the ring's part
};

/** What a save's CStarTrekSaveData is made from (originalGameData). */
struct OriginalGameState {
    std::string dataId;                    // its Object ID, which the team's parts name as a listener
    std::vector<TeamMember> roster;        // the game's officers, in the roster's order
    std::vector<std::string> team;         // the team's, by their ids, in the team's order
    std::map<std::string, std::string> on; // a team member's id: the reference to their part
    std::vector<OriginalRing> rings;       // those chosen
    std::vector<std::string> chosen;       // ids of those chosen
    Campaign campaign;
    std::string mission;     // "Mission 03/Mission 03"
    std::string nextMission; // the same, if none's set
    float missionTime = 0.0f;
    double clock = 0.0;
    const TextObject *objectiveManager = nullptr; // the mission's, as its file has it
    std::vector<Objective> objectives;            // as they stand
    std::vector<bool> discovered;                 // each item definition's, in the program's order (itemOrder)
};

/** The game's CStarTrekSaveData, as a save written by the program would have it. */
std::unique_ptr<TextObject> originalGameData(const OriginalGameState &state, ObjectIds &ids);

} // namespace reluva::stawayteam
