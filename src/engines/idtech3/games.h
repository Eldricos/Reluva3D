// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/client/ref_entity.h"

#include "common/content_layout.h"
#include "common/content_official.h"
#include "common/detection.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::idtech3 {

/**
 * Whose game code it is: which of Reluva's hosts can run the game's own
 * programs (its QVMs and DLLs, whose engine calls are numbered and laid
 * out per game). None: its files can be looked at, but not played.
 */
enum class GameCode { kNone, kEliteForce };

/** A player model's three parts ("model/skin"). */
struct PlayerModels {
    std::string head;
    std::string torso;
    std::string legs;
};

/**
 * What the shared id Tech 3 code needs to know about one game. Everything
 * game-specific the engine does is keyed off this, so another id Tech 3
 * game (Quake III Arena, Jedi Outcast...) is added with a new entry here
 * and its own detection entries, not a new engine.
 */
struct GameInfo {
    std::string gameId;  // stable id stored in the config, e.g. "stvef"
    std::string name;    // shown to the user
    std::string baseDir; // the folder holding the game's own .pk3 files
    GameCode code = GameCode::kNone;
    // How its client game lays out what it adds to the scene; single
    // player's, where it differs.
    RefEntityLayout refEntity;
    RefEntityLayout spRefEntity;
    // The command's button bits for attacking (and the second attack,
    // where the game has one; 0 if not).
    int32_t buttonAttack = 1;
    int32_t buttonAltAttack = 0;
    // Multiplayer's model for a player who hasn't chosen one.
    std::string playerModel;
    // Single player's: the player's name until one is set; its game code
    // and menus (native DLLs beside the
    // game's folder; empty if it has none), the first level, levels that
    // aren't single player's (by name prefix), and the player as each sex.
    std::string spPlayerName;
    std::string spGameDll;
    std::string spUiDll;
    std::string firstMap;
    std::vector<std::string> multiplayerMapPrefixes;
    PlayerModels malePlayer;
    PlayerModels femalePlayer;
    // Its movies: video/<name> and their file type.
    std::string cinematicExtension;
};

/** Every game the engine knows, and one by its id (nullptr if `gameId` isn't one). */
///@{
const std::vector<GameInfo> &games();
const GameInfo *findGame(std::string_view gameId);
///@}

/** The detection table for every game, for MetaEngine::detect. */
const std::vector<GameVariant> &detectionTable();
/**
 * The same games by file names only, for releases not in detectionTable()
 * yet; consulted only when nothing there matches.
 */
const std::vector<GameVariant> &fallbackTable();

/**
 * What a folder holding a game (its install folder: the game folder, and
 * the single-player code beside it) has of it, from the files' signatures:
 * the patch level ("1.0", "1.1", "1.2"), whether single player can run and
 * which release its code is from (empty if unknown), and a description
 * to show ("1.2", "1.2, no single player").
 */
struct Release {
    std::string patch;
    bool singlePlayer = false;
    std::string singlePlayerPatch;
    std::string summary;
    // The Expansion Pack: its pak (pak3.pk3), and its single-player code
    // (beside the game folder, as its own setup leaves it, or in
    // expansion/, as an import does, the 1.x code staying beside it).
    bool expansion = false;
    bool expansionSinglePlayer = false;
};
/** What the install folder `dir` has of the game. */
Release describeRelease(const std::filesystem::path &dir, const GameInfo &game);
/** The official layers an Elite Force folder can hold, by their ids. */
///@{
constexpr const char *kPatchLayer = "patch-1.2";
constexpr const char *kExpansionLayer = "expansion-pack";
///@}
/**
 * The official layers the folder `dir` holds, by their files' signatures:
 * the 1.2 patch (its paks, and the 1.1 single player when that is beside
 * the game folder), then the Expansion Pack on it (its pak, and its single
 * player from expansion/ or beside the game folder). `played` gets the
 * ones the entry plays now: the Expansion Pack only with `expansion`.
 * None for another game, or a folder without both of 1.2's paks.
 */
std::vector<OfficialLayerSplit> officialLayersIn(const std::filesystem::path &dir, const GameInfo &game, bool expansion,
                                                 std::vector<std::string> &played);
/**
 * The official layers an add-on is kept as (MetaEngine::addOnLayers), on
 * a folder that is `folder`: the same as officialLayersIn splits from a
 * folder that has them. Patch 1.2's installer makes kPatchLayer; the
 * Expansion Pack makes kExpansionLayer, after a kPatchLayer of its CD's
 * own copy of 1.2's paks when the folder is 1.0. The CD key files an
 * Expansion Pack's folder holds are left out: they are the player's.
 * @param plan addToImport's plan of the add-on, on an empty plan.
 */
Error addOnLayers(const std::shared_ptr<const ImportPlan> &plan, const GameInfo &game, const Release &folder,
                  bool expansion, std::vector<OfficialLayerPlan> &out);
/**
 * The release ID official layers know `release` by: its patch level, with
 * "-expansion" when the Expansion Pack is in it ("1.2-expansion").
 */
std::string releaseId(const Release &release);

/**
 * The executable roles an official layer names single player's DLLs by
 * (OfficialContent::executables), the menus' beside the game's.
 */
///@{
constexpr const char *kSpGameRole = "sp-game";
constexpr const char *kSpUiRole = "sp-ui";
///@}

/** The Expansion Pack's pak, as the game folder holds it. */
constexpr const char *kExpansionPak = "pak3.pk3";
/** Whether `file` is the Expansion Pack's game DLL or menus DLL (by its name, size and MD5). */
bool isExpansionDll(const std::filesystem::path &file);
/** Whether `file` is the Expansion Pack's pak (by its name, size and MD5). */
bool isExpansionPak(const std::filesystem::path &file);
/**
 * The folder whose single-player DLLs to run: with the Expansion Pack,
 * its own (expansion/, or beside the game folder when those are its);
 * without, the 1.x ones beside it (none when those are the expansion's).
 * Empty if there are none.
 */
std::filesystem::path singlePlayerDir(const std::filesystem::path &dir, const GameInfo &game, bool expansion);

/**
 * A file a patch brings, by its signature (as detection's): where it goes
 * in the game's folder, and the patch level it gives (empty for one that
 * says nothing about it, as the DLLs).
 */
struct PatchFile {
    const char *to;
    const char *md5;
    int64_t size;
    const char *patch;
};
/**
 * The files of the game's patches that Reluva uses (Elite Force's 1.2
 * patch, eliteforcepatch1_2.exe, holds them all: pak1.pk3 from 1.1,
 * pak2.pk3, and single player's DLLs as 1.1 left them); none for other
 * games.
 */
const std::vector<PatchFile> &patchFiles(const GameInfo &game);
/**
 * Every official file of the game Reluva knows, by its signature: its
 * releases' (detectionTable()), its patches' and the Expansion Pack's,
 * whose single-player DLLs are beside the game folder or in expansion/.
 */
std::vector<FileSignature> officialFiles(const GameInfo &game);
/**
 * The player's own files in the game's folder: Elite Force's CD keys, the
 * game's and the Expansion Pack's, in its game folder.
 */
std::vector<std::string> secretFiles(const GameInfo &game);
/**
 * Where a package's files go in the game's folder: Elite Force's paks
 * and the top folders inside them; none for other games. A mod that
 * replaces the game's own code (an fs_game mod) is told by its manifest.
 */
std::optional<ContentLayout> contentLayout(const GameInfo &game);

} // namespace reluva::idtech3
