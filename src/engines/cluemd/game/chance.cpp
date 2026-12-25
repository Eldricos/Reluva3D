// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/chance.h"

#include "common/random.h"

namespace reluva::cluemd {

Chance::Chance(Kind kind, uint32_t seed) : _kind(kind), _last(uint16_t(seed)), _generator(seed) {
}

// 0e31:0007, of which the game takes the low byte (0152:1dbb).
uint8_t Chance::original() {
    _last = uint16_t((_last * 3677 + 3) & 0x7fff);
    return uint8_t(_last);
}

int Chance::below(int n) {
    return _kind == Kind::kOriginal ? original() % n : int(random::below(_generator, uint32_t(n)));
}

Dice Chance::dice() {
    if (_kind == Kind::kOriginal) { // both from one number (05fb:000f)
        const uint8_t drawn = original();
        return {(drawn >> 3) % kDie + 1, drawn % kDie + 1};
    }
    const int first = below(kDie) + 1;
    const int second = below(kDie) + 1;
    return {first, second};
}

void Chance::skip() {
    if (_kind == Kind::kOriginal)
        original();
}

} // namespace reluva::cluemd
