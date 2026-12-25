// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/game/computer.h"

namespace reluva::familyfeud {

// (0x20c9)
size_t ComputerFamily::pick(const Round &round) {
    const size_t answers = round.question().answers.size();
    size_t answer = size_t(_random.byClock(int(answers)));
    while (round.isOpen(answer))
        answer = (answer + 1) % answers;
    return answer;
}

// (0x5fb7)
std::optional<int> RingRace::look(Key key) {
    constexpr int kLooks = 6; // after which the computer rings whatever's pressed
    ++_look;
    if (key == Key::kRing)
        return 0;
    // Another key takes up the look, and the computer misses its moment.
    if ((key == Key::kNone && _look == _computersLook) || _look >= kLooks)
        return 1;
    return std::nullopt;
}

} // namespace reluva::familyfeud
