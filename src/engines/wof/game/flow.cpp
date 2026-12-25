// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/flow.h"

#include "common/events.h"

#include <algorithm>
#include <utility>

namespace reluva::wof {

namespace {

constexpr int kTicksASecond = 64;
constexpr int kPause = 100; // 0x1cc3

} // namespace

Flow::Flow(Screen &screen, const Program &program, Sounds sounds)
    : _screen(screen), _program(program), _sounds(std::move(sounds)), _steps([this](TuneId id) { sound(id); }) {
}

void Flow::begin(uint64_t nowMs, const Next &first) {
    _left = false;
    _startMs = _lastMs = nowMs;
    _now = 0;
    _counted = 0;
    _keyPressed = _endPressed = false;
    _question = Question::kNone;
    _next = {};
    _steps.stop();
    first();
}

void Flow::update(uint64_t nowMs) {
    if (_waitedMs)
        *_waitedMs += nowMs - _lastMs;
    _lastMs = nowMs;
    const uint64_t now = msToTicks(nowMs - _startMs);
    while (!_left && advance(now)) {}
}

// Goes on to the next thing that's due by tick `now`. False if nothing is.
bool Flow::advance(uint64_t now) {
    if (_question == Question::kNone) {
        _steps.update(now);
        if (_steps.playing() || !_next)
            return false;
        // From when the last was over, however late it's looked at.
        _now = _steps.end();
        goOn();
        return true;
    }
    const uint64_t due = _asked + uint64_t(_seconds - _secondsLeft + 1) * kTicksASecond;
    if (!_seconds || now < due)
        return false;
    _now = due;
    _screen.setClock(--_secondsLeft);
    sound(TuneId::kTick);
    if (!_secondsLeft) {
        const Next late = std::exchange(_late, {});
        late();
    }
    return true;
}

void Flow::goOn() {
    // It has a next of its own.
    const Next next = std::exchange(_steps.wasCut() ? _cutShort : _next, {});
    if (_typed == Typed::kKept)
        next();
    else
        lookAtKeys(next);
}

void Flow::handleKey(uint32_t key, uint64_t nowMs) {
    update(nowMs);
    if (_left)
        return;
    if (_question == Question::kNone) {
        _keyPressed = true;
        _endPressed = _endPressed || key == key::kEnd;
        return;
    }
    _now = msToTicks(nowMs - _startMs);
    _counted = _countedAsAsked + int(_now - _asked);
    // It may ask something else, which has its own.
    const OnKey onKey = _onKey;
    onKey(key);
    update(nowMs);
}

void Flow::play(Steps steps, Next next, Typed typed) {
    _question = Question::kNone;
    _waitedMs = nullptr;
    for (const Step &step : steps)
        if (step.ticks)
            _counted = step.ticks;
    _next = std::move(next);
    _cutShort = {};
    _typed = typed;
    _steps.start(std::move(steps), _now, [this] { return _keyPressed && _cutShort; });
}

void Flow::playUntilKey(Steps steps, Next next, Next cut) {
    play(std::move(steps), std::move(next));
    _cutShort = std::move(cut);
}

void Flow::wait(int ticks, Next next) {
    play({{[] {}, ticks}}, std::move(next));
}

void Flow::waitSince(int ticks, Next next, Typed typed) {
    const int counted = std::max(ticks, _counted);
    play({{[] {}, counted - _counted}}, std::move(next), typed);
    _counted = counted;
}

void Flow::pause(Next next) {
    wait(kPause, std::move(next));
}

void Flow::pauseTwice(Next next) {
    play({{[] {}, kPause}, {[] {}, kPause}}, std::move(next));
}

void Flow::lookAtKeys(Next next) {
    const bool end = _endPressed;
    _keyPressed = _endPressed = false;
    if (!end)
        return next();
    // 0x2f7e
    silence();
    _screen.askToLeave();
    ask(Question::kLeave, [this, next = std::move(next)](uint32_t key) {
        if (key == key::kEnd)
            return leave();
        _screen.restoreBoard();
        next();
    });
}

void Flow::ask(Question question, OnKey onKey) {
    _question = question;
    _onKey = std::move(onKey);
    _late = {};
    _waitedMs = nullptr;
    _asked = _now;
    _countedAsAsked = _counted;
    _seconds = 0;
}

void Flow::ask(Question question, int seconds, OnKey onKey, Next late, uint64_t *waitedMs) {
    ask(question, std::move(onKey));
    _late = std::move(late);
    _waitedMs = waitedMs;
    _seconds = _secondsLeft = seconds;
    _countedAsAsked = 0;
    _screen.startClock(seconds);
}

void Flow::leave() {
    _question = Question::kNone;
    _left = true;
}

} // namespace reluva::wof
