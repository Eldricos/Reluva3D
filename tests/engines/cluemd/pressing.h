// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A made-up player for tests: a System that gives one step at each look, an
// event or a look at the screen, and keeps what's played to be heard; and
// events to give it.

#include "common/events.h"
#include "common/headless_system.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

inline Event leave() {
    Event ev;
    ev.type = EventType::kQuit;
    return ev;
}

/** Events, one after the other, or what to do with the screen as it's shown then, or a wait. */
struct Step {
    std::vector<Event> events;
    std::function<void(const Surface &shown)> look;
    uint64_t wait = 0; ///< Milliseconds.
    Step() = default;
    Step(Event ev) : events{ev} {}
    Step(std::vector<Event> evs) : events(std::move(evs)) {}
    Step(std::function<void(const Surface &shown)> see) : look(std::move(see)) {}
};

/** Goes through its steps, the screen shown after each; leaves, as a failure, if there's no next one. */
class PressingSystem : public HeadlessSystem {
public:
    std::vector<Step> steps;
    Hash screens;    ///< Of every different screen shown.
    int changes = 0; ///< How many there were.

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        if (s.pixels == _shown.pixels)
            return;
        _shown = s;
        screens.bytes(s.pixels);
        ++changes;
    }
    bool pollEvent(Event &ev) override {
        _turn = !_turn;
        if (!_turn)
            return false;
        while (_next < steps.size() && steps[_next].events.empty()) {
            if (getMillis() < _last + steps[_next].wait)
                return false;
            const Step step = steps[_next++];
            if (step.look)
                step.look(_shown);
            _last = getMillis();
        }
        _last = getMillis();
        if (_next == steps.size()) {
            fail("out of steps after " + std::to_string(_next));
            ev = leave();
            return true;
        }
        const std::vector<Event> &events = steps[_next].events;
        ev = events[_part++];
        if (_part == events.size()) {
            _part = 0;
            ++_next;
        }
        return true;
    }
    Error startAudio(AudioCallback callback) override {
        _audio = std::move(callback);
        return Error::success();
    }
    void stopAudio() override { _audio = nullptr; }
    /** What's played in the next so many milliseconds, on the left. */
    std::vector<int16_t> hear(int ms) const {
        std::vector<int16_t> left;
        if (!_audio)
            return left;
        std::vector<int16_t> both(size_t(audioRate()) * size_t(ms) / 1000 * 2);
        _audio(both.data(), int(both.size() / 2));
        for (size_t i = 0; i < both.size(); i += 2)
            left.push_back(both[i]);
        return left;
    }
    /** Whether every step was taken, if only in part. */
    bool done() const { return _next + (_part ? 1 : 0) == steps.size(); }

private:
    AudioCallback _audio;
    Surface _shown;
    size_t _next = 0;
    size_t _part = 0; // of the next step's events
    uint64_t _last = 0;
    bool _turn = true; // the first look comes after something is shown
};

inline Event keyDown(uint32_t k) {
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = k;
    return ev;
}

inline Event typed(const std::string &text) {
    Event ev;
    ev.type = EventType::kTextInput;
    std::strncpy(ev.text, text.c_str(), sizeof ev.text - 1);
    return ev;
}

inline Event mouse(EventType type, int x, int y) {
    Event ev;
    ev.type = type;
    ev.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
    ev.mouseX = x;
    ev.mouseY = y;
    return ev;
}

inline Event press(int x, int y) {
    return mouse(EventType::kMouseDown, x, y);
}

inline Event release(int x, int y) {
    return mouse(EventType::kMouseUp, x, y);
}

/** The window losing the focus, or getting it back. */
inline Event focus(bool has) {
    Event ev;
    ev.type = has ? EventType::kFocusGained : EventType::kFocusLost;
    return ev;
}

/** Nothing, for so many seconds. */
inline Step pause(int seconds) {
    Step step;
    step.wait = uint64_t(seconds) * 1000;
    return step;
}

/** A key pressed and let go. */
inline Step tap(uint32_t k) {
    Event up = keyDown(k);
    up.type = EventType::kKeyUp;
    return std::vector<Event>{keyDown(k), up};
}

/** The left button pressed and let go. */
inline Step click(int x, int y) {
    return std::vector<Event>{press(x, y), release(x, y)};
}

} // namespace reluva::test
