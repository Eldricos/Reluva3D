// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/**
 * A player's saved game, `<name>.sav` in the game's save folder
 * (docs/engines/scoobydoo/games/jinx/formats/sav.md). The lists are as long
 * as the file has them, at most as long as the program keeps.
 */
struct SavedGame {
    /** The name typed on the Sign In screen: a to z, 0 to 9 and spaces. */
    std::string name;
    /** The game's flags, 91 of them, each 0 or 1. */
    std::vector<uint8_t> flags;
    /** The game's variables, 26 of them, which the scripts' are by variable 20; kSnacks and the rest name some. */
    std::vector<int32_t> variables;
    /** The toolbar's items, by their numbers in the scripts, at most 4. */
    std::vector<uint32_t> items;
    /** One a scene, by its number (sceneName): 1 once it has been seen. */
    std::vector<uint8_t> scenesSeen;
    /** At most 5; nothing in the program fills it. */
    std::vector<uint32_t> others;
    /** The Sphinx door's hieroglyphs placed, as script entries, -1 for none: at most 5. */
    std::vector<int32_t> hieroglyphs;
};

/** The variables a save's fields have been matched with. */
enum SavedVariable : int {
    kSnacks = 0,
    kScene = 2,       ///< where it was saved, a sceneName
    kLevel = 3,       ///< 0 Spooky, 1 Spookier, 2 Spooktacular
    kMusicVolume = 4, ///< 0 to 1024, as the Sound screen sets them
    kDialogVolume = 5,
    kEffectsVolume = 6,
    kCulprit = 7,          ///< a suspectName
    kFirstClue = 9,        ///< and the four after it: the clues the mystery gives
    kFinalClue = 14,       ///< the treasure's clue
    kMarkedFlagstone = 15, ///< 0 to 3: the map marking it, and picture object 23 + it
    kPyramidSnacksNeeded = 18,
    kSnacksNeeded = 20, ///< to go into the Sphinx
};

/** The flags a save's fields have been matched with. */
enum SavedFlag : int {
    kDoorOpen = 63,        ///< the Sphinx's
    kNewClue = 66,         ///< a clue found and not yet looked at
    kFirstClueFound = 67,  ///< and the five after it, the clues in the order found
    kFirstSuspectMet = 73, ///< and the four after it, by suspectName's numbers
    kDaphneLost = 78,
};

/** Reads a saved game, checking that its counts and ends are the program's. */
Error readSavedGame(const std::vector<uint8_t> &file, SavedGame &out);

/**
 * Writes `game` as the program writes a save (0x4311f0, 0x401370).
 * Fails, writing nothing, for a name or a list the program wouldn't
 * read back.
 */
Error writeSavedGame(const SavedGame &game, std::vector<uint8_t> &out);

/**
 * A new player's game, as the program makes it for `name` on the Sign In
 * screen, before a level is chosen (0x43cc70): no flags, items or scenes
 * seen, one Scooby Snack, the camp as its place, the volumes' starting
 * values, and no hieroglyphs (0x430d77 to 0x430d95, 0x4011a0 to 0x4011ed).
 */
SavedGame newSavedGame(std::string name);

/** A scene's name as the program spells it (SCENE_TOWN), or "" if it has none. */
const char *sceneName(int scene);

/** A suspect's name as the program spells it (SUSPECT_HELMUT), or "". */
const char *suspectName(int suspect);

/** A level's name as the program spells it (LEVEL_SPOOKY), or "". */
const char *levelName(int level);

} // namespace reluva::scoobydoo
