// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC as the game sees it: a screen, a keyboard and a clock
// (docs/engines/noid/systems/screens.md).

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "engines/noid/formats/picture.h"
#include "engines/noid/game/command.h"

#include <cstdint>
#include <deque>
#include <optional>

namespace reluva {
class System;
}

namespace reluva::noid {

class GameSound;

/** What a key asks of the game; nothing for one its PC gives a program no sign of. */
std::optional<Command> commandOf(uint32_t key, uint16_t mods);

/** A key pressed. */
struct KeyPress {
    uint32_t key = key::kUnknown;
    Command command = Command::kOther; ///< What it asks of a game in play.
};

/** The console a game is played on. Once the player has left, no wait lasts and no key is waited for. */
class Console {
public:
    explicit Console(System &system) : _sys(system) {}
    Console(const Console &) = delete;
    Console &operator=(const Console &) = delete;

    /** Sets up the window. */
    Error open();

    /** The screen, shown from the next wait on. */
    Picture &screen() { return *_screen; }
    /** Shows another picture in its place, which has to last until one more is, and is to be drawn on instead. */
    void show(Picture &picture) { _screen = &picture; }
    /** Goes back to a screen of its own. */
    void showOwn() { _screen = &_own; }

    /** What's told of each wait as it begins, which has to outlast them; null for nothing. */
    void setSound(GameSound *sound) { _sound = sound; }

    /** Lets that much time pass, in microseconds, from the end of the last wait: not from now, so none adds up. */
    void wait(int64_t micros);
    /** The same until that many ticks of the PC's clock after this last returned, which is at once if they're over. */
    void waitTicks(int ticks);

    bool hasKey() const { return !_keys.empty(); }
    /** The next key pressed, waiting for it if need be; none once the player has left. */
    KeyPress takeKey();
    void dropKeys() { _keys.clear(); }

    /** Whether the player has closed the window or gone back to the launcher. */
    bool left() const { return _left; }
    /** Leaves, as if they had. */
    void leave() { _left = true; }

private:
    int64_t now() const;
    void update();
    void takeEvents();
    void press(const KeyPress &press);

    System &_sys;
    Picture _own = Picture::blank(kScreenW, kScreenH);
    Picture *_screen = &_own;
    GameSound *_sound = nullptr;
    Surface _surface;
    int64_t _time = 0;  ///< When the last wait ended, on the game's clock, in microseconds.
    int64_t _start = 0; ///< When that clock started, on the system's.
    int64_t _tick = 0;  ///< The PC clock's tick at the end of the last waitTicks().
    std::deque<KeyPress> _keys;
    KeyPress _held; ///< The last key pressed, while it's down: it repeats.
    int64_t _nextRepeat = 0;
    bool _left = false;
};

} // namespace reluva::noid
