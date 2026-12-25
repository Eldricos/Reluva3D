// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/computer.h"

#include <cstddef>
#include <string>

namespace reluva::wof {

namespace {

// The first of `order` that's uncalled, from place `at` on and round again.
char nextUncalled(const std::string &order, int at, const Round &round) {
    for (size_t i = 0; i < order.size(); ++i) {
        const char letter = order[(size_t(at) + i) % order.size()];
        if (round.isUncalled(letter))
            return letter;
    }
    return order[size_t(at)];
}

} // namespace

ComputerPlayer::Move ComputerPlayer::choose(const Round &round) {
    _mood = _chance.between(0, 100);
    _careless = false;
    const int hidden = round.hiddenPercent();
    // In this order (0x0263).
    if (!round.canSpin())
        return Move::kSolve;
    if (hidden > 70)
        return Move::kSpin;
    if (hidden < 20)
        return Move::kSolve;
    if (_mood > 80 && round.player().score > 500 && hidden < 40)
        return Move::kSolve;
    if (_mood > 30)
        return Move::kSpin;
    _careless = _mood < 10;
    return _careless || !round.canBuyVowel() ? Move::kSpin : Move::kVowel;
}

char ComputerPlayer::consonant(const Round &round) {
    // Its order has the likelier letters first (0x0514).
    const int at = _mood < 30 ? _chance.between(7, 13) : _chance.between(0, 6);
    return _careless ? _program.consonants[size_t(at)] : nextUncalled(_program.consonants, at, round);
}

char ComputerPlayer::vowel(const Round &round) {
    return nextUncalled(_program.vowels, _chance.between(0, 4), round);
}

} // namespace reluva::wof
