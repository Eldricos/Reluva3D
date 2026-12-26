// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Where the words of episodes 4 and 5's windows are in their programs' data:
// they're read from there. See docs/engines/keen/formats/galaxy-program.md.

#include <array>
#include <cstdint>

namespace reluva::keen::galaxy {

/** The words of an option that's on or off: those of its menu, and those that say what it now is. */
struct OptionWords {
    uint16_t on = 0;
    uint16_t off = 0;
    uint16_t nowOn = 0;
    uint16_t nowOff = 0;
};

/** A question, and what to press for yes. */
struct QuestionWords {
    uint16_t question = 0;
    uint16_t yes = 0;
};

/** Every place. */
struct Words {
    // While a level's played, and between levels.
    uint16_t levelNames = 0; ///< A table: where the words are in the program, by level.
    uint16_t entering = 0;   ///< The same for what a level starts with.
    uint16_t belowName = 0;  ///< Where the first table has the name of the map's lower part.
    uint16_t enteringBelow = 0;
    uint16_t demo = 0;
    uint16_t oneMoment = 0;
    uint16_t notPast = 0;
    uint16_t tryAgain = 0;
    uint16_t exitToMap = 0;
    uint16_t gameOver = 0;
    uint16_t paused = 0;

    // The status window.
    uint16_t location = 0;
    uint16_t score = 0;
    uint16_t extra = 0;
    uint16_t rescued = 0; ///< 0 where the keycard is shown instead.
    uint16_t keycard = 0;
    uint16_t level = 0;
    std::array<uint16_t, 3> difficulties = {};
    uint16_t keys = 0;
    uint16_t ammo = 0;
    uint16_t keens = 0;
    uint16_t drops = 0;
    uint16_t wetsuit = 0;
    uint16_t noWetsuit = 0;

    // Cheats.
    uint16_t cheat = 0;
    uint16_t cheatKeys = 0;
    uint16_t godOn = 0;
    uint16_t godOff = 0;
    uint16_t freeItems = 0;
    uint16_t jumpOn = 0;
    uint16_t jumpOff = 0;
    uint16_t noClippingOn = 0;
    uint16_t noClippingOff = 0;
    uint16_t slowOn = 0;
    uint16_t slowOff = 0;
    uint16_t extraFrames = 0;
    uint16_t warp = 0;

    // The keys for testing.
    uint16_t borderColor = 0;
    uint16_t activeObjects = 0;
    uint16_t inactiveObjects = 0;
    uint16_t memoryUsage = 0;
    uint16_t memoryLine = 0;
    uint16_t memoryTotal = 0;
    uint16_t recordFrom = 0;
    uint16_t saveDemo = 0;
    uint16_t spriteTest = 0;
    uint16_t spriteLine = 0;
    uint16_t spriteNames = 0;
    uint16_t spriteShift = 0;
    uint16_t prompt = 0; ///< DOS's.

    // The control panel.
    uint16_t noSound = 0;
    uint16_t speaker = 0;
    uint16_t adLib = 0;
    uint16_t quietAdLib = 0;
    uint16_t noMusic = 0;
    uint16_t easy = 0;
    uint16_t normal = 0;
    uint16_t hard = 0;
    std::array<uint16_t, 8> directions = {}; ///< From up and left on, clockwise.
    std::array<uint16_t, 3> buttons = {};
    uint16_t movement = 0;
    uint16_t buttonsMenu = 0;
    uint16_t sound = 0;
    uint16_t music = 0;
    uint16_t options = 0;
    uint16_t useKeyboard = 0;
    std::array<uint16_t, 2> useJoystick = {};
    uint16_t useGamepad = 0;
    uint16_t newGame = 0;
    uint16_t loadGame = 0;
    uint16_t saveGame = 0;
    uint16_t configure = 0;
    uint16_t endGame = 0;
    uint16_t paddleWar = 0;
    uint16_t quit = 0;
    uint16_t returnToGame = 0;
    uint16_t returnToDemo = 0;
    OptionWords scoreBox;
    OptionWords twoButtons;
    OptionWords smooth;
    OptionWords svga;
    uint16_t control = 0;
    uint16_t keyboard = 0;
    uint16_t keyUsed = 0;
    uint16_t anyKey = 0;
    uint16_t anyKeyLoud = 0; ///< In capitals.
    uint16_t backOut = 0;
    QuestionWords endQuestion;
    QuestionWords quitQuestion;
    QuestionWords loadQuestion;
    QuestionWords newQuestion;
    uint16_t arrowsMove = 0;
    uint16_t enterSelects = 0;
    uint16_t escapeBacksOut = 0;
    uint16_t escapeQuits = 0;
    uint16_t typeName = 0;
    uint16_t enterAccepts = 0;
    uint16_t empty = 0;
    uint16_t untitled = 0;
    uint16_t loading = 0;
    uint16_t saving = 0;
    uint16_t quitting = 0;
    uint16_t error = 0;
    uint16_t incomplete = 0;
    uint16_t diskFull = 0;
    uint16_t keen = 0;
    uint16_t computer = 0;
    uint16_t won = 0;
    uint16_t lost = 0;

    // Names of keys: a list of those with one of their own, its names' table, and the others' table.
    uint32_t namedKeys = 0; ///< In the whole program.
    uint16_t namedKeyNames = 0;
    uint16_t keyNames = 0;

    // Things of the title's.
    uint16_t of = 0; ///< Of a page's number.
    uint16_t page = 0;
    uint16_t firstScores = 0; ///< The high scores before anyone plays.
};

} // namespace reluva::keen::galaxy
