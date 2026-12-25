// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/sprites.h"

#include <algorithm>
#include <cstddef>

namespace reluva::keen::galaxy {

void Sprites::put(SpriteHandle &handle, const Shown &shown, Layer layer) {
    if (handle.id < 0) {
        if (_free.empty()) {
            _free.push_back(int(_entries.size()));
            _entries.emplace_back();
        }
        handle.id = _free.back();
        _free.pop_back();
    } else if (_entries[size_t(handle.id)].layer == layer) {
        _entries[size_t(handle.id)].shown = shown;
        return;
    } else {
        leave(handle.id);
    }
    _entries[size_t(handle.id)] = {shown, layer};
    auto &order = _order[size_t(layer)];
    order.insert(order.begin(), handle.id);
}

void Sprites::leave(int id) {
    std::erase(_order[size_t(_entries[size_t(id)].layer)], id);
}

void Sprites::erase(SpriteHandle &handle) {
    if (handle.id < 0)
        return;
    leave(handle.id);
    _free.push_back(handle.id);
    handle.id = -1;
}

void Sprites::clear() {
    *this = {};
}

std::vector<const Sprites::Shown *> Sprites::in(Layer layer) const {
    std::vector<const Shown *> out;
    for (const int id : _order[size_t(layer)])
        out.push_back(&_entries[size_t(id)].shown);
    return out;
}

} // namespace reluva::keen::galaxy
