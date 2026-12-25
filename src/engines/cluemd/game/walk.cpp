// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/walk.h"

#include <algorithm>
#include <utility>

namespace reluva::cluemd {

Walk::Walk(std::vector<uint8_t> places, size_t walked, Dice dice)
    : _places(std::move(places)), _walked(walked), _dice(dice),
      _steps(dice.total() + int(_places.size() - 1 - walked)) {
}

void Walk::begin(uint8_t place, Dice dice) {
    _places = {place};
    _walked = 0;
    _dice = dice;
    _steps = dice.total();
}

void Walk::end() {
    begin(_places[_walked], {});
}

bool Walk::passes(uint8_t place) const {
    return std::ranges::find(_places, place) != _places.end();
}

// The first die goes down to nothing, then the second (04b9:0bf8); back up,
// the second is filled first (04b9:0bbb).
void Walk::add(uint8_t place) {
    _places.push_back(place);
    --(_dice.first ? _dice.first : _dice.second);
}

void Walk::takeBack() {
    _places.pop_back();
    ++(_dice.second == kDie ? _dice.first : _dice.second);
}

uint8_t Walk::step() {
    --_steps;
    return _places[++_walked];
}

} // namespace reluva::cluemd
