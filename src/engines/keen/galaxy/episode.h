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
    uint16_t carried = 0;  ///< Standing on what moves, if that's another.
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
    uint16_t gone = 0;   ///< Behind a door that leads out of the level, if any does.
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

/** How many items there are: keys, points, a life, ammunition, and episode 5's keycard. */
constexpr size_t kItemCount = 13;

/** What's picked up: states and pictures. */
struct ItemStates {
    int16_t kind = 0;    ///< What Object::kind has for them.
    uint16_t lying = 0;  ///< One that's an object.
    uint16_t rising = 0; ///< What it was worth, going up.
    uint16_t splash = 0;
    int16_t life = 0;                              ///< The picture of a life.
    std::array<int16_t, kItemCount> pictures = {}; ///< By number, the first of two; 0 for one there isn't.
    std::array<int16_t, kItemCount> worth = {};    ///< Pictures of what each is worth.
};

/** A place seen from an object's. */
struct StarsPlace {
    int x = 0;
    int y = 0;
};

/** Platforms that sink under Keen. */
struct PlatformStates {
    int16_t kind = 0; ///< What Object::kind has for every platform.
    uint16_t waits = 0;
    uint16_t sinks = 0;
    uint16_t rises = 0;
    int most = 0x7fff; ///< How far one sinks in a step, if it falls further.
};

/** Keen on the map. */
struct MapStates {
    uint16_t stands = 0;
    uint16_t walks = 0;
    /** Pictures of him walking, by the way he goes from up on round; the third after each is of him standing. */
    std::array<int16_t, 8> pictures = {};
};

/** The high scores, on the level that's made for them. */
struct ScorePlaces {
    int level = 0;
    int left = 0; ///< Of the names, in pixels.
    int top = 0;
    int right = 0; ///< Of the points.
    uint8_t color = 0;
    bool showsRescued = false;
};

/** Where to find what both episodes show and play, each by its own numbers: chunks, songs and sounds. */
struct Screens {
    size_t title = 0;
    size_t story = 0;  ///< The picture behind it.
    int storySong = 0; ///< By the level that has it, as the other songs.
    int helpSong = -1; ///< -1 for none.
    int endingSong = 0;
    size_t entering = 0;  ///< The picture as a level starts; those of its spinning part follow.
    size_t helpHand = 0;  ///< What points at the help's lines.
    size_t endingKey = 0; ///< The key to press; the next is the same, down.
    size_t panel = 0;     ///< The first of the control panel's pictures.
    size_t box = 0;       ///< The back of the panel's boxes; the post, the rope, the paddle and the ball follow.
    int paddleSounds = 0; ///< The first of five.
    /** Colours of the opening's letters, of the same turned white, and of the story: places in the data. */
    ///@{
    size_t lettersColors = 0;
    size_t whiteLettersColors = 0;
    size_t storyColors = 0;
    ///@}
    ScorePlaces scores;
};

/** An episode's own part. */
struct Episode {
    int number = 0;
    std::span<const Function<Action>> actions;
    std::span<const Function<Contact>> contacts;
    Words words;
    KeenStates keen;
    ItemStates items;
    int16_t stunnedKind = 0;              ///< What Object::kind has for a creature with stars over it.
    int awakeRange = 0;                   ///< How far from the view things stay awake, in tiles.
    int waterLevel = -1;                  ///< One that Keen swims in.
    uint16_t saveSign = 0;                ///< What says that a file is a saved game.
    bool keepsGear = false;               ///< From level to level.
    int holderSound = 0;                  ///< A key's holder being filled.
    size_t story = 0;                     ///< Where the story is in the whole program.
    std::array<size_t, 2> openings = {};  ///< Chunks of the giant letters: the first words, and Keen's name.
    std::array<size_t, 4> credits = {};   ///< Chunks of the pictures between them.
    std::array<size_t, 5> helpTexts = {}; ///< Chunks, in the order of the menu.
    PlatformStates platforms;
    MapStates map;
    Screens screens;
    /** The chunk of the ending's text. */
    size_t (*endingText)(const Game &game) = nullptr;
    /** What follows once somebody is rescued from a level, or its machine is broken; whether the game is won. */
    bool (*goOn)(Game &game, int level) = nullptr;
    /** What's shown once no lives are left. */
    void (*endGame)(Game &game) = nullptr;
    /** Has the level end the way that wins the game: a cheat. */
    void (*win)(World &world) = nullptr;
    /** Whether Keen is on the lower of the map's two parts, whose names the words have apart; none for one part. */
    bool (*isBelow)(const World &world) = nullptr;
    /** Breaks the fuse that Keen lands on; none without fuses. */
    void (*breakFuse)(World &world, const Object &keen) = nullptr;
    /** Whether he can go through the door he's at, a common one or a wide one; has him do it if so. */
    bool (*openDoor)(World &world, Object &keen, bool wide) = nullptr;
    /** Clears what were places of a saved object's second pictures. */
    void (*restore)(Object &object) = nullptr;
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
