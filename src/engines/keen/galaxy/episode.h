// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What episodes 4 and 5 don't share: which of the program's functions does
// what, what starts in a level, and where Keen's states are.

#include "engines/keen/galaxy/words.h"
#include "engines/keen/galaxy/world.h"

#include <array>
#include <cstdint>
#include <span>

namespace reluva::keen::galaxy {

/** A function of the program, by where it is in it, and Reluva's for it. */
template<typename Does>
struct Function {
    uint32_t at = 0;
    Does does = nullptr;
};

/** Keen's states, by their places in the program's data. */
struct KeenStates {
    uint16_t stand = 0;
    uint16_t wait = 0;     ///< Looking about, after a while.
    uint16_t shrug = 0;    ///< After a while more.
    uint16_t moon = 0;     ///< The same at one place.
    uint16_t read = 0;     ///< Sits down with a book.
    uint16_t stopRead = 0; ///< Puts it away.
    uint16_t lookUp = 0;
    uint16_t lookingUp = 0;
    uint16_t lookDown = 0;
    uint16_t lookingDown = 0;
    uint16_t stopLookDown = 0;
    uint16_t frozen = 0;
    std::array<uint16_t, 2> die = {};
    std::array<uint16_t, 2> dieInWater = {};
    uint16_t shoot = 0;
    uint16_t shootUp = 0;
    uint16_t useSwitch = 0;
    uint16_t useKey = 0;
    uint16_t walkTo = 0; ///< A door or a switch.
    uint16_t enter = 0;  ///< A door.
    uint16_t pole = 0;
    uint16_t climbPole = 0;
    uint16_t slidePole = 0;
    uint16_t poleShoot = 0;
    uint16_t poleShootUp = 0;
    uint16_t poleShootDown = 0;
    std::array<uint16_t, 4> walk = {};
    uint16_t startPogo = 0;
    uint16_t pogo = 0;
    uint16_t jump = 0;
    std::array<uint16_t, 2> fall = {};
    uint16_t airShoot = 0; ///< As `airShootUp` and `airShootDown`, its second state fires.
    uint16_t airShootUp = 0;
    uint16_t airShootDown = 0;
    uint16_t hang = 0; ///< From a ledge.
    std::array<uint16_t, 4> climb = {};
    uint16_t shot = 0;
    uint16_t burst = 0;  ///< A shot that has hit something.
    uint16_t holder = 0; ///< What opens the door of a key's holder.
};

/** What's picked up: states and pictures. */
struct ItemStates {
    uint16_t rising = 0; ///< What it was worth, going up.
    uint16_t splash = 0;
    int16_t life = 0;                   ///< The picture of a life.
    std::array<int16_t, 12> worth = {}; ///< Pictures of what each is worth, by number.
};

/** A place seen from an object's. */
struct StarsPlace {
    int x = 0;
    int y = 0;
};

/** An episode's own part. */
struct Episode {
    int number = 0;
    std::span<const Function<Action>> actions;
    std::span<const Function<Contact>> contacts;
    Words words;
    KeenStates keen;
    ItemStates items;
    int waterLevel = -1;                  ///< One that Keen swims in.
    int twicePictured = -1;               ///< A kind of which a second picture is shown.
    size_t story = 0;                     ///< Where the story is in the whole program.
    std::array<size_t, 2> openings = {};  ///< Chunks of the giant letters: the first words, and Keen's name.
    std::array<size_t, 4> credits = {};   ///< Chunks of the pictures between them.
    std::array<size_t, 5> helpTexts = {}; ///< Chunks, in the order of the menu.
    size_t endingText = 0;
    int toRescue = 0; ///< How many win the game.
    /** What's said once one of them is. */
    void (*thank)(Game &game) = nullptr;
    /** The box of a kind that's clipped whole. */
    WholeSize (*wholeSize)(int kind) = nullptr;
    /** Puts in the level what its info layer has at a place. */
    void (*spawn)(World &world, int x, int y, int number) = nullptr;
    /** The score box's state while it's played, and in a demo. */
    ///@{
    uint16_t scoreBox = 0;
    uint16_t demoBox = 0;
    ///@}
    int16_t scoreBoxPicture = 0;
    int16_t starsPicture = 0; ///< The first of three.
    /** Where the stars go over a stunned creature of a kind, from its place. */
    StarsPlace (*stars)(int kind) = nullptr;
    /** Has the map as the levels done leave it. */
    void (*startMap)(World &world) = nullptr;
    /** What the map's tiles do to Keen on it. */
    Action touchMap = nullptr;
};

/** The episode of a number, 4 or 5. */
const Episode &episodeOf(int number);

} // namespace reluva::keen::galaxy
