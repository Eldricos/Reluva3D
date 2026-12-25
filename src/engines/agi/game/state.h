// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace reluva::agi {

/** The variables the interpreter itself sets or reads (docs/engines/agi/games/mumg/systems/scripts.md). */
namespace variable {
constexpr uint8_t kRoom = 0;
constexpr uint8_t kLastRoom = 1;
constexpr uint8_t kPlayerEdge = 2; ///< The edge the player is at, by its number in `edge`.
constexpr uint8_t kScore = 3;
constexpr uint8_t kEdgeFigure = 4; ///< Another figure that is at an edge, and which edge.
constexpr uint8_t kFigureEdge = 5;
constexpr uint8_t kDirection = 6; ///< The player's.
constexpr uint8_t kMostScore = 7;
constexpr uint8_t kUnknownWord = 9; ///< Which of the words typed isn't known, from 1.
constexpr uint8_t kCycleTicks = 10; ///< The least time from one cycle to the next.
constexpr uint8_t kSeconds = 11;    ///< The clock: then minutes, hours and days.
constexpr uint8_t kPlayerView = 16;
constexpr uint8_t kKey = 19;
constexpr uint8_t kComputer = 20;
constexpr uint8_t kWindowTime = 21; ///< Half seconds a message stays before it goes by itself; 0 for until a key.
constexpr uint8_t kVoices = 22;     ///< How many a sound is played with: 1 or 3.
constexpr uint8_t kQuieter = 23;    ///< How many steps the player has turned the sound down by.
constexpr uint8_t kMostTyped = 24;
constexpr uint8_t kDisplay = 26;
} // namespace variable

/** The flags the interpreter itself sets or reads. */
namespace flag {
constexpr uint8_t kOnWater = 0; ///< The player's feet are all on water.
constexpr uint8_t kUnseen = 1;  ///< The player was drawn, but all of it behind something.
constexpr uint8_t kTyped = 2;   ///< The player has typed something.
constexpr uint8_t kOnSignal = 3;
constexpr uint8_t kUnderstood = 4; ///< `said` had what was typed.
constexpr uint8_t kNewRoom = 5;    ///< The room's first cycle.
constexpr uint8_t kRestarted = 6;
constexpr uint8_t kKeepsNoEvents = 7; ///< What is loaded and drawn isn't kept for saved games.
constexpr uint8_t kSound = 9;         ///< Sounds are heard.
constexpr uint8_t kThreeVoices = 11;  ///< A sound is played with all its parts.
constexpr uint8_t kRestored = 12;
constexpr uint8_t kMenus = 14;       ///< The menus can be opened.
constexpr uint8_t kWindowStays = 15; ///< The next message is left on the screen, and nothing waits for a key.
} // namespace flag

/** A picture's edges, as the variables number them. */
namespace edge {
constexpr uint8_t kNone = 0;
constexpr uint8_t kTop = 1; ///< Or the horizon.
constexpr uint8_t kRight = 2;
constexpr uint8_t kBottom = 3;
constexpr uint8_t kLeft = 4;
} // namespace edge

/** What the scripts keep and share with the interpreter. */
struct State {
    std::array<uint8_t, 256> variables{};
    std::array<bool, 256> flags{};
    std::array<std::string, 24> strings;
    bool playerControl = true; ///< The player moves the first figure, not the scripts.
    std::string fault;         ///< Why the game can't go on; empty while it can.

    /** Stops the game, for the first reason given. */
    void fail(const std::string &why) {
        if (fault.empty())
            fault = why;
    }
};

/**
 * The game's random numbers: the original's own generator, so that the same
 * seed gives the same game (0x70e5).
 */
class Dice {
public:
    /** Starts from a seed; the original takes the computer's clock. */
    explicit Dice(uint16_t seed) : _seed(seed) {}

    /** The next number, 0-255. */
    uint8_t roll() {
        _seed = uint16_t(_seed * 0x7c4d + 1);
        return uint8_t(_seed ^ _seed >> 8);
    }
    /** The next number, 0 to `n` - 1. */
    uint8_t below(int n) { return uint8_t(roll() % n); }

private:
    uint16_t _seed;
};

} // namespace reluva::agi
