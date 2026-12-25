// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"
#include "engines/engine.h"
#include "engines/paganitzu/audio/speaker.h"
#include "engines/paganitzu/game/show.h"
#include "engines/paganitzu/ui/controls.h"

#include <cstdint>
#include <string>

namespace reluva::paganitzu {

/**
 * The PC that Part 1's program finds itself on: its clock, its keys and
 * its speaker. The program holds everything while it waits, so each wait
 * here shows the screen and reads the player's controls meanwhile.
 *
 * A tick is one of the PC's clock, 18.2 a second, and BASIC's TIMER, which
 * the program waits by, moves with them. Once the player leaves, no wait
 * takes any time.
 */
class Console {
public:
    /** How many of the PC timer's clocks a tick is. */
    static constexpr uint64_t kTickClocks = 65536;

    /** All must outlive it. The screen is what's shown, as it is at the time. */
    Console(System &system, const GameTarget &target, const Surface &screen);
    ~Console();
    Console(const Console &) = delete;
    Console &operator=(const Console &) = delete;

    /** Opens the window; the game goes on without sound when there is none. */
    Error open();
    bool isLeaving() const { return _leaving; }

    /** The PC timer's clocks (audio::kPcTimerClock a second), and the ticks they make. */
    ///@{
    uint64_t clock() const;
    uint64_t tick() const { return clock() / kTickClocks; }
    ///@}
    void waitForClock(uint64_t clock);
    void waitForTick(uint64_t tick) { waitForClock(tick * kTickClocks); }
    /** Waits till so many ticks have come, the first of them perhaps at once. */
    void delay(int ticks) { waitForTick(tick() + uint64_t(ticks)); }
    /** For what the original does as fast as it can. */
    void pause(int milliseconds);
    /** Waits for a key that closes a box, for so many ticks at most, or for as long as it takes when 0. */
    void waitForKey(int ticks = 0);

    void play(SoundEffect effect);
    bool isSoundOn() const { return _speaker.isOn(); }
    void setSoundOn(bool on) { _speaker.setOn(on); }

    Controls &controls() { return _controls; }

private:
    void readControls();
    void show();

    System &_system;
    const GameTarget &_target;
    const Surface &_screen;
    audio::Mixer _mixer;
    Speaker _speaker;
    Controls _controls;
    bool _isHeard = false;
    bool _leaving = false;
    uint64_t _shownAt = 0; // in milliseconds
};

} // namespace reluva::paganitzu
