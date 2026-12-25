// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/ui/console.h"

#include <cstdint>
#include <functional>
#include <random>

namespace reluva::paganitzu::part2 {

/**
 * What Al dreams in room 15, once the walls have slid shut and he has
 * slipped (docs/engines/paganitzu/systems/room-events.md#als-dream): a
 * visitor from another game, played in the room itself.
 */
class Dream {
public:
    enum class End {
        kWoken,
        kSkipped,     ///< By the player; the room is to be drawn again.
        kInterrupted, ///< `half` was false.
    };

    static constexpr int kLastCell = 125; ///< The visitor's, to the end.

    /** All must outlive it. @param half What goes on in the room meanwhile, a half step each time. */
    Dream(Painter &painter, Console &console, std::mt19937 &random, const std::function<bool()> &half)
        : _painter(painter), _console(console), _random(random), _half(half) {}

    /** @param closeBox Draws the room again where the last text was. */
    End play(const std::function<void()> &closeBox);

private:
    // Each of these is false once the dream is over before its end.
    bool alSlips();
    bool signRises();
    bool visitorComes();
    bool visitorTakesHat();
    bool signSinks();
    bool tell(const std::function<void()> &closeBox);

    /** Goes on once so many ticks are over, unless the player skips the rest. */
    bool wait(int ticks);
    /** The same with a half step of the room's before. */
    bool half();
    bool walk(int from, int to, int step, int firstTile, int y);
    bool playAbout(int seconds);
    void leap();
    void lookAround();
    void draw(int number, Point at);
    /** A picture's upper rows, as it comes out of the floor. */
    void drawTop(int number, Point at, int rows);
    /** The sign on its post, so many rows out of the floor. */
    void drawSign(int out);
    void toggle(int firstTile, Point at);

    Painter &_painter;
    Console &_console;
    std::mt19937 &_random;
    const std::function<bool()> &_half;
    End _end = End::kWoken;
    uint64_t _start = 0;
    bool _second = false; // of the visitor's two pictures
};

} // namespace reluva::paganitzu::part2
