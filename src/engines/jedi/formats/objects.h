// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/formats/text.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * What stands in a level (.o; docs/engines/jedi/games/darkforces/formats/o.md).
 * Names are in capitals, as the game reads them.
 */
struct LevelObjects {
    struct Object {
        /** SPRITE, FRAME, 3D, SOUND, SPIRIT or SAFE. */
        std::string kind;
        int data = 0; // its picture, model or sound, in the list for its kind
        Fixed x = 0;
        Fixed y = 0; // down
        Fixed z = 0;
        /** In the game's angles, 16383 to a whole turn. */
        ///@{
        int pitch = 0;
        int yaw = 0;
        int roll = 0;
        ///@}
        /** From which difficulty it is there: 1 to 3, or -1 to -3 for up to that one. */
        int difficulty = 0;
        std::vector<Setting> settings;
    };

    std::vector<std::string> models;  // PODS: .3do files
    std::vector<std::string> sprites; // SPRS: .wax files
    std::vector<std::string> frames;  // FMES: .fme files
    std::vector<std::string> sounds;  // .voc files
    std::vector<Object> objects;
};

/** Lines it doesn't know are passed over, as in the game. */
Error parseObjects(const std::vector<uint8_t> &data, LevelObjects &out);

/**
 * What a level does: its lifts, doors, switches... (.inf;
 * docs/engines/jedi/games/darkforces/formats/inf.md). Names are in capitals.
 */
struct LevelScript {
    /** One CLASS: a machine or a trigger, and its settings. */
    struct Part {
        std::string kind; // ELEVATOR, TRIGGER or TELEPORTER
        std::string type; // the machine's: DOOR, MOVE_FLOOR...; may be empty
        std::vector<Setting> settings;
    };

    struct Item {
        /** LEVEL, SECTOR or LINE. */
        std::string kind;
        std::string name;              // the sector's
        int wall = -1;                 // a LINE's, in its sector
        std::vector<Setting> settings; // before the first CLASS
        std::vector<Part> parts;
    };

    std::vector<Item> items;
};

/** Lines it doesn't know are passed over, as in the game. */
Error parseScript(const std::vector<uint8_t> &data, LevelScript &out);

/**
 * One of a level's goals, met by picking something up or by a trigger
 * (.gol; docs/engines/jedi/games/darkforces/formats/gol.md).
 */
struct Goal {
    int number = 0; // its place in the PDA's list
    bool isItem = false;
    int value = 0; // which item, or which trigger
};

Error parseGoals(const std::vector<uint8_t> &data, std::vector<Goal> &out);

} // namespace reluva::jedi
