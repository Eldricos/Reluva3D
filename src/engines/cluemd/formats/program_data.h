// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/cluemd/formats/pictures.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// What the game keeps in its program rather than in files of its own: its
// text, its board, and the small pictures that go on it (docs/engines/cluemd/formats/program-data.md).
// Read from the player's own EGACLUE.EXE or CGACLUE.EXE, since none is Reluva's
// to ship. They differ only in the small pictures and the pointers.

namespace reluva::cluemd {

/** How many of each there are; the tables below are in the game's own order. */
///@{
constexpr int kSuspects = 10;
constexpr int kWeapons = 8;
constexpr int kRooms = 12; // cards; the Cloak Room, a thirteenth, has none
///@}

/** A menu of the bar at the top of the board. */
struct Menu {
    std::string title;
    std::vector<std::string> items; // a row of dashes is a line between them
};

/** The game's text. A `|` in it starts a new line. */
struct GameText {
    std::vector<std::string> suspects;      // kSuspects
    std::vector<std::string> introductions; // one for each suspect
    std::vector<std::string> rooms;         // kRooms, then the Cloak Room
    std::vector<std::string> weapons;       // kWeapons
    std::vector<std::string> players;       // who plays a suspect: neutral, human or a computer's three
    std::vector<std::string> prompts;       // what to choose, for snooping, suggesting and accusing
    std::vector<std::string> remarks;       // what a computer player says
    std::vector<std::string> about;         // the lines of About CLUE
    std::vector<std::string> messages;      // everything else, in the program's order
    std::vector<Menu> menus;
};

/**
 * The board, in squares of 8 pixels on BOARD's screen: a position is one's
 * number, from the top left, 40 to a row.
 */
struct Board {
    static constexpr int kColumns = 40;
    static constexpr int kPositions = kColumns * 25;

    /** What a place's number says it is: up to the next one's first. */
    ///@{
    static constexpr int kFirstSnoop = 166;
    static constexpr int kFirstRoom = 175; // in the order of GameText::rooms
    static constexpr int kCloakRoom = 187;
    static constexpr int kFirstOther = 188; // the gate, a step from the stairs; the stairs; and two panels to click
    static constexpr int kPlaces = 192;
    ///@}
    static constexpr int kStairs = 81;
    static constexpr int kStairsArea = 189; // chosen, it's kStairs
    static constexpr int kDonePanel = 190;
    static constexpr int kSuggestPanel = 191;

    /** Whether a place is a room: many can stand there, and the Cloak Room counts. */
    static bool isRoom(int place) { return place >= kFirstRoom && place < kFirstOther; }
    /** Whether it's where one player looks at another's card. */
    static bool isSnoop(int place) { return place >= kFirstSnoop && place < kFirstRoom; }
    /** The place at a position, a square's or an area's (0498:00e9); -1 if there's none. */
    int placeAt(int position) const;

    /** Somewhere to be, and the places one step from it. */
    struct Place {
        uint16_t position = 0;
        std::vector<uint8_t> ways;
    };
    std::array<Place, kPlaces> places;

    /** Where up to ten people stand in each room, in the order they come. */
    std::array<std::array<uint16_t, kSuspects>, kRooms + 1> standing = {};

    /** The rectangle that counts as a room, or another place, from its first position to its last. */
    struct Area {
        uint16_t first = 0;
        uint16_t last = 0;
    };
    std::array<Area, kPlaces - kFirstRoom> areas;

    /** The top left of the board's enlarged view of each room. */
    std::array<uint16_t, kRooms> views = {};

    /** A place someone comes into a room from (another room, by a secret passage), and where in it they appear. */
    struct Door {
        uint16_t place = 0;
        uint16_t inside = 0;
    };
    std::array<Door, 36> doors;
};

/** The mouse pointer's shapes: 16 lines of 16 pixels, or of 20 on CGA, kSeeThrough round them (pictures.h). */
///@{
enum PointerShape : uint8_t { kMagnifyingGlass, kArrow, kPointerShapes };
constexpr int kPointerSize = 16;
///@}

/** The board's small pictures, by number as the game draws them (0152:213a). */
///@{
constexpr int kToken = 0;         // a suspect's; one for each
constexpr int kCurrentToken = 10; // the same, for whose turn it is
constexpr int kRoomToCome = 20;   // in a room the way goes to
constexpr int kEmptyToken = 21;   // what a token flashes with
constexpr int kDiceNumber = 22;   // 0 to 6
constexpr int kDicePanel = 29;
constexpr int kSuggestPanel = 30;
constexpr int kRollingDice = 31; // 5, the last without numbers; narrower on CGA
constexpr int kTurnDone = 36;
constexpr int kStepToCome = 37; // over a square, black where it isn't kSeeThrough
constexpr int kStepTaken = 38;
constexpr int kPieces = 39;
///@}

/** All that's read from the program. */
struct ProgramData {
    GameText text;
    Board board;
    std::vector<Surface> pieces; // kPieces
    std::array<Surface, kPointerShapes> pointers;
};

/** Reads the data of the program for `display`, wherever in it that is; fails if any isn't found. */
Error readProgramData(const std::vector<uint8_t> &file, Display display, ProgramData &out);

} // namespace reluva::cluemd
