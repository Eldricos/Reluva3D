// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/objects.h"

namespace reluva::keen::galaxy {

void Objects::clear() {
    _all.assign(size_t(kMost), {});
    _free.clear();
    for (int i = kMost - 1; i >= 0; --i)
        _free.push_back(i);
    _first = nullptr;
    _last = nullptr;
}

Object &Objects::add() {
    if (_free.empty()) {
        _spare = {};
        return _spare;
    }
    const int number = _free.back();
    _free.pop_back();
    Object &object = _all[size_t(number)];
    object = {};
    object.number = number;
    object.activity = Activity::kAwake;
    object.clipping = Clipping::kNormal;
    object.previous = _last;
    (_last ? _last->next : _first) = &object;
    _last = &object;
    return object;
}

void Objects::remove(Object &object) {
    if (&object == &_spare)
        return;
    (object.next ? object.next->previous : _last) = object.previous;
    (object.previous ? object.previous->next : _first) = object.next;
    _free.push_back(object.number);
}

} // namespace reluva::keen::galaxy
