// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/host/menu_pointer.h"

#include <cstddef>

namespace reluva::factor5 {

namespace {

// Frames the game is given to move its pointer before the movement counts
// as lost: it drops what comes while it loads.
constexpr int kFramesToMove = 10;
constexpr int kMostTries = 3;

} // namespace

void MenuPointer::moveTo(int x, int y) {
    _target = {x, y};
    _tries = 0;
}

void MenuPointer::frameShown() {
    if (_given == std::array<int, 2>{} || ++_frames < kFramesToMove)
        return;
    _given = {};
    _frames = 0;
    if (++_tries >= kMostTries)
        _target.reset();
}

std::array<int, 2> MenuPointer::movement(std::array<int, 2> at) {
    if (at != _at) {
        _at = at;
        _given = {};
        _frames = 0;
    }
    if (!_target)
        return {};
    if (at == *_target && _given == std::array<int, 2>{}) {
        _target.reset();
        return {};
    }
    std::array<int, 2> more{};
    for (size_t i = 0; i < more.size(); ++i) {
        more[i] = (*_target)[i] - at[i] - _given[i];
        _given[i] += more[i];
    }
    return more;
}

void MenuPointer::reset() {
    *this = {};
}

} // namespace reluva::factor5
