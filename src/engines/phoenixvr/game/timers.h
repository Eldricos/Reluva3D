// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the game runs every frame on time: the gauge, a variable filled
// in so many seconds and shown on the screen, and the scripts' timers,
// variables taken to a value with events on the way. See
// docs/engines/phoenixvr/games/shmummy/systems/timers.md.

#include "engines/phoenixvr/formats/save.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

class Interpreter;

/**
 * The gauge (0x48c4c0): a variable taken from what it is to 1 in so many
 * seconds, shown as one of 11 pictures; when full, an event or a warp.
 */
class Gauge {
public:
    /** The screen slot it's shown in, and where, by its pictures' middle (0x41c870). */
    static constexpr int kSlot = 100;
    static constexpr int kX = 626;
    static constexpr int kY = 160;
    static constexpr int kFrames = 11;
    /** The event `Gauge_Show`'s gauge runs when full (0x41c9f5). */
    static constexpr int kShowEvent = 1000;

    /**
     * `Gauge_Show(progress, seconds[, warp])` (0x41c940): the variable isn't
     * set. The torches' gauge has their callback (0x41f895).
     */
    void show(const std::string &progress, float seconds, const std::string &warp, int event = kShowEvent,
              bool torches = false);

    /** `Gauge_Hide`: it stays as it was, not shown. */
    void hide() { _state.shown = false; }

    /** Whether the gauge is on the screen. */
    bool shown() const { return _state.shown; }

    /** Whether it has the torches' callback: saved as the function's address, any not 0 (0x410fce). */
    bool torches() const;

    /** What a frame of the gauge comes to. */
    struct Tick {
        bool empty = false;       // its slot emptied: it's hidden, or a menu is over it
        std::optional<int> frame; // the picture shown now, 0 to 10
        bool full = false;        // it filled this frame
    };

    /**
     * A frame (0x41c580): with `paused`, the time not counted. The time is
     * kept, but the variable only moves once 3 seconds' worth of the
     * times since the gauge last moved have been added up, which comes
     * to a few tenths of a second after it's shown (0x41c62e). With the
     * torches' callback, `callback` is given the seconds since shown and
     * says 2 for the time out (0x41c707).
     */
    Tick step(Interpreter &in, float seconds, bool paused, const std::function<int(float)> &callback = {});

    /** The event or the warp it ends in. */
    ///@{
    int event() const { return _state.event; }
    const std::string &warp() const { return _state.warp; }
    ///@}

    /** As a save keeps it, and put back from one: the time then counted from now (0x40f3c0). */
    ///@{
    const SavedGauge &saved() const { return _state; }
    void restore(const SavedGauge &state) {
        _state = state;
        _sinceLast = 0;
    }
    ///@}

private:
    SavedGauge _state;
    float _sinceLast = 0; // the time since the variable last moved
};

/** A timer of the scripts' (`Timer_Start`, 0x41cb10). */
struct Timer {
    std::string variable;
    float seconds = 1; // to move the variable by 1; below 0 when it goes down
    float target = 1;
    int endEvent = 0;   // run once the variable is at the target
    int frameEvent = 0; // run every frame it moves
};

/** The scripts' timers: a level's, let go at its end (0x41c510), not saved. */
class Timers {
public:
    /** `Timer_Start(variable, seconds, target, endEvent, frameEvent)`: added after the others, even with its name used. */
    void start(Interpreter &in, Timer timer);

    /** `Timer_Stop(variable)`: the last one started for it taken out, no event run. */
    void stop(const std::string &variable);

    /** Takes every timer out, no event run. */
    void clear() { _timers.clear(); }

    /** The timers running, in the order they started. */
    const std::vector<Timer> &timers() const { return _timers; }

    /**
     * A frame (0x41ccf0): the timers at their target taken out and their
     * end events run; then each moved on by `seconds`, one that gets past
     * its target put at it, taken out and both its events run; then the
     * frame event of each one left. `event` runs a warp's test; it may
     * start and stop timers.
     */
    void step(Interpreter &in, float seconds, const std::function<void(int)> &event);

private:
    std::vector<Timer> _timers;
};

} // namespace reluva::phoenixvr
