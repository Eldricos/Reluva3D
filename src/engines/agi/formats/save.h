// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/agi/formats/objects.h"
#include "graphics/draw.h"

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

/** How a figure's cels follow each other. */
enum class Cycling : uint8_t { kForward, kToLast, kToFirst, kBackward };

/** A figure: the player, or anything else that a room's scripts can move. This much of it is in a saved game. */
struct SavedFigure {
    uint8_t number = 0; ///< 0 is the player.
    /** Its left edge and its lowest row, in a picture's pixels; and where it was before its last step. */
    ///@{
    int x = 0;
    int y = 0;
    int lastX = 0;
    int lastY = 0;
    ///@}
    uint8_t view = 0;
    uint8_t loop = 0;
    uint8_t cel = 0;
    int width = 0; ///< Its cel's; kept from the last one while it has none.
    int height = 0;
    uint8_t priority = 0;
    uint8_t direction = 0; ///< 0 standing still; 1 up, and on clockwise to 8, up and left.
    Motion motion = Motion::kNormal;
    Cycling cycling = Cycling::kForward;
    uint8_t stepSize = 0; ///< Pixels a step.
    /** Cycles from one step, or cel, to the next, and how many are left. */
    ///@{
    uint8_t stepTime = 0;
    uint8_t stepsLeft = 0;
    uint8_t celTime = 0;
    uint8_t celsLeft = 0;
    ///@}
    uint16_t flags = 0; ///< The bits above.
    /**
     * What it was told, by a command that gives it something to do. As in
     * the original they share these bytes, so that one can spoil another's:
     * - end.of.loop, reverse.loop: the flag to set at the end.
     * - move.obj: x, y, the step size to go back to, the flag to set there.
     * - follow.ego: how near to come, the flag to set there, and how far
     *   it still goes another way, having been in something's way.
     * - wander: how many steps it still goes this way.
     */
    std::array<uint8_t, 4> told{};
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

    /** How many of the file's events of 2 bytes it takes. */
    size_t length() const { return kind == Kind::kAddToPicture ? 1 + added.size() / 2 : 1; }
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

/** How a saved game had the screen's rows of letters. */
struct SavedText {
    int foreground = 0;
    bool onWhite = false; ///< The letters are black on white, whatever the foreground.
    bool typing = false;  ///< The player can type between cycles.
    int typingRow = 0;
    char cursor = 0; ///< 0 for none.
    bool statusShown = false;
    int statusRow = 0;
    int pictureRow = 0; ///< The picture's first.
};

/** A saved game. */
struct SavedGame {
    std::string description; ///< The name the player gave it.
    std::string gameId;      ///< What the game calls itself: set.game.id.
    std::array<uint8_t, 256> variables{};
    std::array<bool, 256> gameFlags{};
    uint32_t ticks = 0;         ///< Time since the game was started, in twentieths of a second, pauses too.
    int horizon = 0;            ///< The row figures don't go above.
    Rect block;                 ///< The part of the picture figures don't walk into, or out of; empty for none.
    bool playerControl = false; ///< The player moves the first figure, not the scripts.
    int picture = 0;            ///< The one last drawn.
    std::array<std::string, 24> strings;
    std::vector<SavedKey> keys;
    SavedText text;
    int mostEvents = 0; ///< How many events of 2 bytes there's room for: script.size.
    std::vector<SavedFigure> figures;
    std::vector<Item> items;
    std::vector<SavedEvent> events;
    std::vector<SavedStart> starts;
    size_t size = 0; ///< Bytes read, to the end of the last part.
};

/** What tells one saved game from another. */
struct SaveHeader {
    std::string description; ///< The name the player gave it.
    std::string gameId;      ///< What the game calls itself; empty if the file isn't a saved game.
};

/** Reads only that, as is done to list saved games. */
SaveHeader readSaveHeader(std::span<const uint8_t> file);

/**
 * Reads a saved game of interpreter 2.915's.
 * @return An error if it's cut short, or isn't one.
 */
Error parseSave(std::span<const uint8_t> file, SavedGame &out);

/**
 * Writes a saved game as the interpreter does, but for what it doesn't look
 * at when it loads one, which is 0 here: the places in its memory, and how
 * many loops and cels a figure's view has.
 * @return Nothing if more was loaded and drawn than a file has room for.
 */
std::vector<uint8_t> writeSave(const SavedGame &game);

} // namespace reluva::agi
