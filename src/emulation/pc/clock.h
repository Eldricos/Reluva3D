// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>

namespace reluva::pc {

/**
 * The PC's master clock in Hz: the 14.31818 MHz crystal (four times NTSC's
 * colour carrier) every device's time is a fraction of: the 8254's input
 * is a twelfth of it, and an OPL's samples come every 288 of its cycles.
 */
inline constexpr uint64_t kClockRate = 14318180;

/**
 * The machine's time, in master clock cycles since it was made, and the
 * events its devices wait for (docs/common/pc/devices.md#the-clock).
 *
 * Events due at the same cycle run in the order they were scheduled, so
 * the same program and the same input run the same way. On the
 * processor's thread only.
 */
class Scheduler {
public:
    /** A scheduled event's key, for cancel(). */
    struct Id {
        uint64_t at = 0;
        uint64_t order = 0;
        bool operator==(const Id &) const = default;
    };
    /** What runs at its cycle; `at` is that cycle, which now() also gives then. */
    using Event = std::function<void(uint64_t at)>;

    uint64_t now() const { return _now; }
    /**
     * Runs `event` once time reaches `at`; at once, by the next advanceTo(),
     * if that's already past. An event may schedule and cancel others.
     */
    Id schedule(uint64_t at, Event event);
    /** Takes back an event not yet run; an Id already run or cancelled does nothing. */
    void cancel(const Id &id);
    /** The cycle the first event waits for, or ~0 with none. */
    uint64_t next() const { return _events.empty() ? ~uint64_t(0) : _events.begin()->first.first; }
    /**
     * Moves time on to `to`, running each event due by then at its own
     * cycle, in order. Time never goes back: an earlier `to` does nothing.
     */
    void advanceTo(uint64_t to);

    /** Whether `id` is still waiting to run. */
    bool waiting(const Id &id) const { return _events.contains(std::make_pair(id.at, id.order)); }
    /** Events scheduled so far: the next one's order. */
    uint64_t order() const { return _order; }
    /**
     * For loading a saved machine: no events, time at `now` and the count
     * at `order`. Its devices put theirs back with sync(SavedState &, Id &, Event).
     */
    void restart(uint64_t now, uint64_t order);
    /** Its time and count, saved or loaded; its events are put back by their devices (sync(SavedState &, Id &, Event)). */
    void sync(SavedState &s);
    /**
     * A device's event, held as its Id: whether it's still waiting, and
     * its key. On loading, a waiting one is put back at the same key with
     * `event`, so events at one cycle run in the order they did.
     */
    void sync(SavedState &s, Id &id, Event event);

private:
    uint64_t _now = 0;
    uint64_t _order = 0;
    std::map<std::pair<uint64_t, uint64_t>, Event> _events; // by (cycle, order)
};

/**
 * How the processor's instructions turn into the machine's time: at a
 * fixed number a second, the same on every machine and every run (for
 * tests and recordings), or by the wall clock, as a game is played.
 */
class Pace {
public:
    /** At `instructionsPerSecond` (not 0) instructions a second, counted from `executed`. */
    static Pace fixed(uint64_t instructionsPerSecond, uint64_t executed = 0);
    /**
     * By the host's steady clock, from now; with a `limit`, at most that
     * many instructions a second, as a slower processor would run.
     */
    static Pace wallClock(uint64_t limit = 0);

    bool isFixed() const { return _rate != 0; }
    /** At the wall clock, its instructions a second at most; 0 for none. */
    uint64_t limit() const { return _limit; }
    uint64_t instructionsPerSecond() const { return _rate; }
    /**
     * The cycles to add to the machine's time since the last call, with
     * the processor's executed() at `executed`. A fixed pace keeps the
     * remainder of each call's division, so none is lost between calls.
     */
    uint64_t elapsed(uint64_t executed);
    /**
     * Instructions for `cycles` cycles from now at a fixed pace (at least
     * one, when `cycles` isn't 0); a guess at the wall clock's, from a
     * 100 MHz processor *(guessed)*.
     */
    uint64_t instructionsFor(uint64_t cycles) const;
    /** At the wall clock, time since the last elapsed() left out: the machine was stopped meanwhile (paused). */
    void resume();
    /** Time not counted by elapsed(): a halted processor's, skipped to its next event at a fixed pace. */
    void skip(uint64_t executed);
    /** At the wall clock, the host time at which `cycles` more cycles have passed since the last elapsed(). */
    std::chrono::steady_clock::time_point wallTimeIn(uint64_t cycles) const;
    /**
     * Where it's got to, saved or loaded; its kind and rate are the
     * machine's settings. At the wall clock, a load starts its time from
     * now, as resume() does.
     */
    void sync(SavedState &s);

private:
    Pace() = default;

    uint64_t _rate = 0;      // instructions a second; 0 at the wall clock
    uint64_t _limit = 0;     // at the wall clock, at most this many a second
    uint64_t _executed = 0;  // executed() at the last call
    uint64_t _remainder = 0; // cycles x rate not yet a whole cycle, below _rate
    std::chrono::steady_clock::time_point _last;
    uint64_t _nanoRemainder = 0; // nanoseconds x kClockRate not yet a whole cycle
};

} // namespace reluva::pc
