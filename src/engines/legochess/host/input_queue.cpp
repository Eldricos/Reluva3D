// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legochess/host/input_queue.h"

namespace reluva::legochess {

void InputQueue::track(const Event &event) {
    switch (event.type) {
    case EventType::kKeyDown:
        _keys.insert(event.key);
        break;
    case EventType::kKeyUp:
        _keys.erase(event.key);
        break;
    case EventType::kMouseDown:
        _buttons.insert(event.button);
        break;
    case EventType::kMouseUp:
        _buttons.erase(event.button);
        break;
    default:
        break;
    }
    if (event.type == EventType::kMouseMove || event.type == EventType::kMouseDown ||
        event.type == EventType::kMouseUp) {
        _x = event.mouseX;
        _y = event.mouseY;
    }
}

std::vector<Event> InputQueue::takeWhenIdle(uint32_t ms) {
    if (++_looks < kWaitLooks || ms - _changed < kWaitMs)
        return {};
    return take(ms);
}

std::vector<Event> InputQueue::takeAtFrame(uint32_t ms) {
    _looks = 0;
    return take(ms);
}

std::vector<Event> InputQueue::take(uint32_t ms) {
    std::vector<Event> out;
    std::set<uint32_t> keysChanged;
    while (!_events.empty()) {
        const Event &event = _events.front();
        const bool key = event.type == EventType::kKeyDown || event.type == EventType::kKeyUp;
        if (key && !event.repeat && !keysChanged.insert(event.key).second)
            break;
        // After a button, the pointer too waits: the program would take
        // the click for where the pointer went next.
        const bool button = event.type == EventType::kMouseDown || event.type == EventType::kMouseUp;
        if (key || button)
            _changed = ms;
        track(event);
        out.push_back(event);
        _events.pop_front();
        if (button)
            break;
    }
    return out;
}

void InputQueue::releaseAll() {
    // What will be held once the queued events have been given.
    InputQueue after = *this;
    for (const Event &event : _events)
        after.track(event);
    for (const MouseButton button : after._buttons) {
        Event up;
        up.type = EventType::kMouseUp;
        up.button = button;
        up.mouseX = after._x;
        up.mouseY = after._y;
        _events.push_back(up);
    }
    for (const uint32_t key : after._keys) {
        Event up;
        up.type = EventType::kKeyUp;
        up.key = key;
        _events.push_back(up);
    }
}

} // namespace reluva::legochess
