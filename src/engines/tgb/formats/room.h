// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tgb/formats/script.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

// The objects a script makes, and the game's rooms, read from the compiled
// scripts without running them: for tools and the data viewer. The game's
// own objects come from running the scripts
// (docs/engines/tgb/games/majestymanor/systems/rooms.md).

namespace reluva::tgb {

/** An object as a script writes it. */
struct WrittenObject {
    std::string className; ///< Empty if the script works it out.
    std::string name;
    std::map<std::string, std::string> fields; ///< Those set to a plain value, their names in lower case.

    /** A field's value (its name in lower case), or `otherwise` without it. */
    std::string field(const std::string &key, const std::string &otherwise = "") const;
};

/** Every object the code makes, in order, those in functions too. */
std::vector<WrittenObject> writtenObjects(const std::vector<Instruction> &code);

/** A picture in a room. */
struct Sprite {
    struct Point {
        float x;
        float y;
    };
    std::string name;
    std::string kind;     ///< Its `class`: clutter, prop, props or battery.
    std::string imageMap; ///< Its picture's name in the scripts.
    std::string picture;  ///< Its picture's file, from the game's folder, without the extension; empty if not found.
    float x = 0;          ///< Its middle, from the room's.
    float y = 0;
    float width = 0;
    float height = 0;
    float rotation = 0; ///< Degrees.
    int layer = 0;
    bool flipX = false;
    bool flipY = false;
    bool visible = true;
    bool usesMouse = false;
    std::vector<Point> outline; ///< Where a click finds it: -1 to 1 across it. Empty for all of it.
};

/** A room as its scripts have it before the game starts. */
struct Room {
    std::string name;
    std::vector<Sprite> sprites; ///< In the order they're drawn.

    /** Reads the room of a name that roomNames gives. */
    Error read(const std::filesystem::path &game, const std::string &roomName);
};

/** The rooms' names, in order, in lower case. */
std::vector<std::string> roomNames(const std::filesystem::path &game);

/** A room's size in its own units, its middle being 0, 0, and the window's it fills, in pixels. */
///@{
constexpr int kRoomWidth = 844;
constexpr int kRoomHeight = 768;
constexpr int kRoomWindowWidth = 845;
constexpr int kRoomWindowHeight = 768;
///@}

} // namespace reluva::tgb
