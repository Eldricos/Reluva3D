// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/agi/game/input.h"

#include <algorithm>

namespace reluva::agi {

void InputQueue::add(const InputEvent &event) {
    // The original's ring of 20 always keeps one free (0x44a7).
    constexpr size_t kMost = 19;
    if (_events.size() < kMost)
        _events.push_back(event);
}

void InputQueue::addDirection(uint8_t direction) {
    if (direction != 0 || _holdKeys)
        add({InputEvent::Kind::kDirection, direction});
}

bool InputQueue::hasDirection() const {
    return std::ranges::any_of(_events,
                               [](const InputEvent &event) { return event.kind == InputEvent::Kind::kDirection; });
}

std::optional<InputEvent> InputQueue::take() {
    if (_events.empty())
        return std::nullopt;
    const InputEvent event = _events.front();
    _events.pop_front();
    return event;
}

std::optional<uint16_t> InputQueue::takeKey() {
    while (const std::optional<InputEvent> event = take())
        if (event->kind == InputEvent::Kind::kKey)
            return event->value;
    return std::nullopt;
}

void KeyMap::add(uint16_t key, uint8_t controller) {
    constexpr size_t kMost = 39; // the original's table (0x145 in agidata.ovl)
    if (_keys.size() < kMost)
        _keys.push_back({key, controller});
}

std::optional<uint8_t> KeyMap::find(uint16_t key) const {
    for (const SavedKey &known : _keys)
        if (known.key == key)
            return uint8_t(known.controller);
    return std::nullopt;
}

} // namespace reluva::agi
