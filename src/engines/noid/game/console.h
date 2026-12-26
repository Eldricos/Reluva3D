// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC as the game sees it: a screen, a keyboard, a joystick and a clock
// (docs/engines/noid/systems/screens.md).

#pragma once

#include "common/types.h"
#include "engines/noid/formats/picture.h"
#include "engines/noid/game/command.h"
#include "engines/noid/game/controls.h"

#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

namespace reluva {
class System;
}

namespace reluva::noid {

class GameSound;

/** The console a game is played on. Once the player has left, no wait lasts and no key is waited for. */
class Console {
public:
    explicit Console(System &system, Controls controls = Controls()) : _sys(system), _controls(std::move(controls)) {}
    Console(const Console &) = delete;
    Console &operator=(const Console &) = delete;

    /** Sets up the window, with the card's colours and pixels. */
    Error open(Card card = Card::kEga);

    /** The screen, shown from the next wait on. */
    Picture &screen() { return *_screen; }
    /** Shows another picture in its place, which has to last until one more is, and is to be drawn on instead. */
    void show(Picture &picture) { _screen = &picture; }
    /** Goes back to a screen of its own. */
    void showOwn() { _screen = &_own; }
    /** Copies the screen to the Hercules, which shows nothing new until then; for the others there's no need. */
    void refresh();

    /** What's told of each wait as it begins, which has to outlast them; null for nothing. */
    void setSound(GameSound *sound) { _sound = sound; }

    /** Lets that much time pass, in microseconds, from the end of the last wait: not from now, so none adds up. */
    void wait(int64_t micros);
    /** The same until that many ticks of the PC's clock after this last returned, which is at once if they're over. */
    void waitTicks(int ticks);

    bool hasKey() const { return !_keys.empty(); }
    /** The next key pressed, waiting for it if need be; none once the player has left. */
    KeyPress takeKey();
    /** Forgets the keys pressed, and the joystick's buttons. */
    void dropKeys();
    /** The joystick, with each button that's down or was since the last time. */
    Stick stick() { return _controls.stick(); }
    /** Whether the player cheats. */
    bool cheating() const { return _controls.cheating(); }

    /** Whether the player has closed the window or gone back to the launcher. */
    bool left() const { return _left; }
    /** Leaves, as if they had. */
    void leave() { _left = true; }

private:
    int64_t now() const;
    void update();
    void takeEvents();
    void press(const std::vector<KeyPress> &presses);

    System &_sys;
    Controls _controls;
    Picture _own = Picture::blank(kScreenW, kScreenH);
    Picture *_screen = &_own;
    GameSound *_sound = nullptr;
    Card _card = Card::kEga;
    Surface _surface;   ///< What the monitor shows.
    int64_t _time = 0;  ///< When the last wait ended, on the game's clock, in microseconds.
    int64_t _start = 0; ///< When that clock started, on the system's.
    int64_t _tick = 0;  ///< The PC clock's tick at the end of the last waitTicks().
    std::deque<KeyPress> _keys;
    int64_t _nextRepeat = 0; ///< Of the last one, while it's held.
    bool _left = false;
};

} // namespace reluva::noid
