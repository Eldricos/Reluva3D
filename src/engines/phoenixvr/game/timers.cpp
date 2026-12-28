// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/timers.h"

#include "engines/phoenixvr/game/interpreter.h"

#include <algorithm>
#include <cmath>

namespace reluva::phoenixvr {

void Gauge::show(const std::string &progress, float seconds, const std::string &warp, int event, bool torches) {
    _state.shown = true;
    _state.progress = progress;
    _state.warp = warp;
    _state.event = event;
    _state.slot = kSlot;
    _state.frames = kFrames;
    _state.duration = seconds;
    _state.elapsed = 0;
    // None is 0, 0, 0, -1 (0x41c9ec); the torches' the function's jump, 0x401640, and 0, 0, 0 (0x41f942).
    _state.callback = {};
    if (torches)
        _state.callback = {0x40, 0x16, 0x40, 0x00};
    else
        std::fill(_state.callback.begin() + 12, _state.callback.end(), uint8_t(0xff));
    _sinceLast = 0;
}

bool Gauge::torches() const {
    return std::any_of(_state.callback.begin(), _state.callback.begin() + 4, [](uint8_t b) { return b != 0; });
}

Gauge::Tick Gauge::step(Interpreter &in, float seconds, bool paused, const std::function<int(float)> &callback) {
    Tick tick;
    if (!_state.shown || paused) {
        _sinceLast = 0;
        tick.empty = true;
        return tick;
    }
    const float was = in.variable(_state.progress).value_or(0);
    if (was == 1)
        return tick;
    _sinceLast += seconds;
    _state.elapsed += _sinceLast;
    if (_state.elapsed < 3)
        return tick;
    const float v = _state.duration > 0 ? std::min(1.0f, was + _sinceLast / _state.duration) : 1.0f;
    _sinceLast = 0;
    in.setVariable(_state.progress, v);
    tick.frame = int(10 * v);
    const int code = torches() && callback ? callback(_state.elapsed) : 0;
    tick.full = v == 1 || code == 2;
    return tick;
}

void Timers::start(Interpreter &in, Timer timer) {
    // Going down when the variable starts over the target (0x41cbf0).
    timer.seconds = std::fabs(timer.seconds);
    if (in.variable(timer.variable).value_or(0) > timer.target)
        timer.seconds = -timer.seconds;
    _timers.push_back(std::move(timer));
}

void Timers::stop(const std::string &variable) {
    for (size_t n = _timers.size(); n-- > 0;)
        if (_timers[n].variable == variable) {
            _timers.erase(_timers.begin() + std::ptrdiff_t(n));
            return;
        }
}

void Timers::step(Interpreter &in, float seconds, const std::function<void(int)> &event) {
    // The events may start and stop timers, so each is looked at by its place, the list checked afresh.
    for (size_t n = _timers.size(); n-- > 0;) {
        if (n >= _timers.size())
            continue;
        const Timer &t = _timers[n];
        if (in.variable(t.variable).value_or(0) != t.target)
            continue;
        const int end = t.endEvent;
        _timers.erase(_timers.begin() + std::ptrdiff_t(n));
        event(end);
    }
    for (size_t n = _timers.size(); n-- > 0;) {
        if (n >= _timers.size())
            continue;
        const Timer t = _timers[n];
        const std::optional<float> was = in.variable(t.variable);
        if (!was)
            continue;
        const float v = *was + seconds / t.seconds;
        in.setVariable(t.variable, v);
        if (t.seconds > 0 ? v <= t.target : v >= t.target)
            continue;
        in.setVariable(t.variable, t.target);
        _timers.erase(_timers.begin() + std::ptrdiff_t(n));
        event(t.frameEvent);
        event(t.endEvent);
    }
    for (size_t n = 0; n < _timers.size(); n++)
        event(_timers[n].frameEvent);
}

} // namespace reluva::phoenixvr
