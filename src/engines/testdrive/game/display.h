// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's window, the clock it goes by and the keys typed in it:
// docs/engines/testdrive/systems/screens.md.

#include "common/events.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/testdrive/game/canvas.h"
#include "engines/testdrive/game_data.h"

#include <cstdint>
#include <deque>

namespace reluva::testdrive {

/** A key typed, as DOS gives it: its letter, or for one that has none where it is on the keyboard, times 256. */
using DosKey = uint16_t;

namespace doskey {
constexpr DosKey kNone = 0;
constexpr DosKey kBackspace = 0x08;
constexpr DosKey kEnter = 0x0d;
constexpr DosKey kEscape = 0x1b;
constexpr DosKey kUp = 0x4800;
constexpr DosKey kLeft = 0x4b00;
constexpr DosKey kRight = 0x4d00;
constexpr DosKey kDown = 0x5000;
constexpr DosKey kInsert = 0x5200;
constexpr DosKey kDelete = 0x5300;
constexpr DosKey kClosed = 0xffff; ///< None: the player has closed the game.
} // namespace doskey

/**
 * The picture on the screen, which one screen of the game leaves to the
 * next, and the waits between its changes. It's shown as time passes, so
 * a wait has to follow each change. Once the player has closed the game no
 * wait takes any time, and those for a key give kClosed.
 */
class Display {
public:
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 200;

    /** `system` and `data` have to outlive this. */
    Display(System &system, const GameData &data);

    /** Opens the window. */
    Error open();
    bool isClosed() const { return _isClosed; }

    Canvas &screen() { return _screen; }

    /** Starts a wait of so many ticks, 100 a second, in place of the one there was. */
    void startWait(int ticks) { _waitEnd = _tick + uint64_t(ticks); }
    /** The last key typed since it was last asked, or the next until that wait's end; kNone if there's none. */
    DosKey waitForKey();
    /** Until that wait's end. A key typed meanwhile is kept. */
    void waitOut();
    void pause(int ticks);
    /** For as long as it takes. */
    DosKey waitForAnyKey();
    /** Forgets the keys typed so far. */
    void dropKeys();
    /** Whether keys come by the letters they make, as for typing a name, and none is lost to the next. */
    void setTyping(bool isTyping);

    /** For a drive, which has its own way with keys: waits for the next tick. False once the game is closed. */
    bool waitForTick();
    /** The next thing that's happened, but for the game's closing; false if there's none. */
    bool nextEvent(Event &event);

private:
    void takeKeys();
    void takeKey(DosKey key);
    void show();

    System &_system;
    const GameData &_data;
    Canvas _screen;
    Surface _picture; ///< What's shown.
    uint64_t _tick = 0;
    uint64_t _start = 0;   ///< When the first tick was, by the system's clock.
    uint64_t _shownAt = 0; ///< The tick it was last shown at.
    uint64_t _waitEnd = 0;
    std::deque<DosKey> _keys;
    bool _isTyping = false;
    bool _isPaused = false;
    bool _isClosed = false;
};

} // namespace reluva::testdrive
