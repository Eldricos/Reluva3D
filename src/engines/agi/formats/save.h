// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/agi/formats/objects.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::agi {

/** Bits of a figure's flags: those that a command sets, and those the interpreter does. */
///@{
constexpr uint16_t kDrawn = 0x1;            ///< draw
constexpr uint16_t kIgnoresBlocks = 0x2;    ///< ignore.blocks
constexpr uint16_t kFixedPriority = 0x4;    ///< set.priority
constexpr uint16_t kIgnoresHorizon = 0x8;   ///< ignore.horizon
constexpr uint16_t kUpdated = 0x10;         ///< start.update
constexpr uint16_t kCycling = 0x20;         ///< start.cycling
constexpr uint16_t kAnimated = 0x40;        ///< animate.obj
constexpr uint16_t kBlocked = 0x80;         ///< It has stopped at the edge of the block.
constexpr uint16_t kIgnoresObjects = 0x200; ///< ignore.objs
constexpr uint16_t kPlaced = 0x400;         ///< It was just put somewhere, and its next step is none.
constexpr uint16_t kKeepsCel = 0x1000;      ///< Its next change of cel is none.
constexpr uint16_t kFixedLoop = 0x2000;     ///< fix.loop
constexpr uint16_t kStuck = 0x4000;         ///< Its last step didn't move it.
///@}

/** How a figure moves by itself. */
enum class Motion : uint8_t { kNormal, kWander, kFollowPlayer, kMoveTo };

/** A figure on the screen, or one that could be, as a saved game has it. */
struct SavedFigure {
    uint8_t number = 0; ///< 0 is the player.
    int x = 0;          ///< Its left edge, in a picture's pixels.
    int y = 0;          ///< Its bottom row.
    uint8_t view = 0;
    uint8_t loop = 0;
    uint8_t cel = 0;
    uint8_t priority = 0;
    uint8_t direction = 0; ///< 0 standing still; 1 up, and on clockwise to 8, up and left.
    Motion motion = Motion::kNormal;
    uint8_t stepSize = 0;  ///< Pixels a step.
    uint8_t stepTime = 0;  ///< Cycles from one step to the next.
    uint8_t cycleTime = 0; ///< Cycles from one cel to the next.
    uint16_t flags = 0;
};

/** Something the scripts loaded or drew, done again in order when a saved game is loaded. */
struct SavedEvent {
    /** What was done, by its number in the file. */
    enum class Kind : uint8_t {
        kLoadLogic,
        kLoadView,
        kLoadPicture,
        kLoadSound,
        kDrawPicture,
        kAddToPicture,
        kDiscardPicture,
        kDiscardView,
        kOverlayPicture,
    };
    Kind kind = Kind::kLoadLogic;
    uint8_t number = 0; ///< Of what was loaded or drawn; 0 for kAddToPicture.
    /** kAddToPicture: the view, loop, cel, x, y, and the priority with the margin above it (bits 4-7). */
    std::array<uint8_t, 6> added{};
};

/** A key that works a controller. */
struct SavedKey {
    uint16_t key = 0; ///< The character in the low byte; or 0 there and the key's scan code above it.
    uint16_t controller = 0;
};

/** Where a loaded script starts from the next time it's run (set.scan.start). */
struct SavedStart {
    uint16_t logic = 0;
    uint16_t offset = 0; ///< In its code.
};

/** A saved game. */
struct SavedGame {
    std::string description; ///< The name the player gave it.
    std::string gameId;      ///< What the game calls itself: set.game.id.
    std::array<uint8_t, 256> variables{};
    std::array<bool, 256> gameFlags{};
    uint32_t ticks = 0;         ///< Time since the game was started, in twentieths of a second, pauses too.
    int horizon = 0;            ///< The row figures don't go above.
    bool playerControl = false; ///< The player moves the first figure, not the scripts.
    int picture = 0;            ///< The one last drawn.
    std::array<std::string, 24> strings;
    std::vector<SavedKey> keys;
    std::vector<SavedFigure> figures;
    std::vector<Item> items;
    std::vector<SavedEvent> events;
    std::vector<SavedStart> starts;
    size_t size = 0; ///< Bytes read, to the end of the last part.
};

/**
 * Reads a saved game of interpreter 2.915's.
 * @return An error if it's cut short, or isn't one.
 */
Error parseSave(std::span<const uint8_t> file, SavedGame &out);

} // namespace reluva::agi
