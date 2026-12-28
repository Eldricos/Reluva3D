// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/clock.h"

namespace reluva::pc {

namespace {

constexpr uint64_t kNanosecond = 1000000000;
// A wall-clock slice's instructions a second, for run()'s slices only: the
// time itself is the host's.
constexpr uint64_t kWallGuess = 100000000;

} // namespace

Scheduler::Id Scheduler::schedule(uint64_t at, Event event) {
    const Id id{at, _order++};
    _events.emplace(std::make_pair(id.at, id.order), std::move(event));
    return id;
}

void Scheduler::cancel(const Id &id) {
    _events.erase(std::make_pair(id.at, id.order));
}

void Scheduler::advanceTo(uint64_t to) {
    while (!_events.empty() && _events.begin()->first.first <= to) {
        auto first = _events.begin();
        const uint64_t at = first->first.first;
        Event event = std::move(first->second);
        _events.erase(first);
        if (at > _now)
            _now = at;
        event(_now);
    }
    if (to > _now)
        _now = to;
}

void Scheduler::restart(uint64_t now, uint64_t order) {
    _events.clear();
    _now = now;
    _order = order;
}

void Scheduler::sync(SavedState &s) {
    s.part("scheduler");
    uint64_t now = _now;
    uint64_t order = _order;
    s.io(now);
    s.io(order);
    if (s.isLoading())
        restart(now, order);
}

void Scheduler::sync(SavedState &s, Id &id, Event event) {
    bool waiting = !s.isLoading() && this->waiting(id);
    s.io(waiting);
    s.io(id.at);
    s.io(id.order);
    if (!s.isLoading() || !waiting || s.error())
        return;
    if (id.order >= _order || id.at < _now)
        s.fail("an event the machine's time or count is past");
    else
        _events.emplace(std::make_pair(id.at, id.order), std::move(event));
}

void Pace::sync(SavedState &s) {
    s.part("pace");
    s.io(_executed);
    s.io(_remainder);
    s.io(_nanoRemainder);
    if (s.isLoading() && !isFixed())
        _last = std::chrono::steady_clock::now();
}

Pace Pace::fixed(uint64_t instructionsPerSecond, uint64_t executed) {
    Pace p;
    p._rate = instructionsPerSecond ? instructionsPerSecond : 1;
    p._executed = executed;
    return p;
}

Pace Pace::wallClock(uint64_t limit) {
    Pace p;
    p._limit = limit;
    p._last = std::chrono::steady_clock::now();
    return p;
}

uint64_t Pace::elapsed(uint64_t executed) {
    if (isFixed()) {
        const uint64_t run = executed - _executed;
        _executed = executed;
        // The instructions times the clock's rate over theirs, the remainder
        // carried; in two steps, so a long run doesn't overflow.
        const uint64_t whole = run / _rate * kClockRate;
        const uint64_t part = (run % _rate) * kClockRate + _remainder;
        _remainder = part % _rate;
        return whole + part / _rate;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now <= _last)
        return 0;
    const auto ns = uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now - _last).count());
    _last = now;
    const uint64_t whole = ns / kNanosecond * kClockRate;
    const uint64_t part = (ns % kNanosecond) * kClockRate + _nanoRemainder;
    _nanoRemainder = part % kNanosecond;
    return whole + part / kNanosecond;
}

uint64_t Pace::instructionsFor(uint64_t cycles) const {
    if (cycles == 0)
        return 0;
    const uint64_t rate = isFixed() ? _rate : _limit ? _limit : kWallGuess;
    // The instructions whose cycles reach `cycles`, the remainder counted.
    const uint64_t wanted = cycles / kClockRate * rate;
    const uint64_t part = (cycles % kClockRate) * rate;
    const uint64_t more = part > _remainder ? (part - _remainder + kClockRate - 1) / kClockRate : 0;
    const uint64_t n = wanted + more;
    return n ? n : 1;
}

void Pace::resume() {
    if (!isFixed())
        _last = std::chrono::steady_clock::now();
}

void Pace::skip(uint64_t executed) {
    _executed = executed;
    _remainder = 0;
}

std::chrono::steady_clock::time_point Pace::wallTimeIn(uint64_t cycles) const {
    const uint64_t ns = cycles / kClockRate * kNanosecond + (cycles % kClockRate) * kNanosecond / kClockRate;
    return _last + std::chrono::nanoseconds(ns);
}

} // namespace reluva::pc
