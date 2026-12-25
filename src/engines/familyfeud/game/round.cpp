// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/game/round.h"

#include <algorithm>

namespace reluva::familyfeud {

Round::Round(const Question &question, int number)
    : _question(question), _open(question.answers.size()), _worth(std::max(number, 1)), _member(number) {
}

size_t Round::openCount() const {
    return size_t(std::count(_open.begin(), _open.end(), true));
}

void Round::ring(int family) {
    _first = _family = family;
    _stage = Stage::kFaceOff;
}

Verdict Round::answer(std::optional<size_t> given) {
    if (given && _open[*given])
        return Verdict::kUsed;
    if (given) {
        _open[*given] = true;
        _pot += _question.answers[*given].points * _worth;
    }

    const int other = 1 - _family;
    switch (_stage) {
    case Stage::kFaceOff: {
        _faceOff[size_t(_family)] = given;
        if (_family == _first && given != size_t(0)) {
            _family = other;
            break;
        }
        // The higher on the board wins, not the one with more points (0x6c0c).
        const auto &[one, two] = _faceOff;
        if (one || two) {
            _family = one && (!two || *one < *two) ? 0 : 1;
            _stage = Stage::kChoice;
        } else {
            _family = _first;
            _stage = Stage::kEither;
        }
        break;
    }
    case Stage::kEither:
        if (given)
            _stage = Stage::kChoice;
        else
            _family = other;
        break;
    case Stage::kBoard:
        if (!given && ++_strikes == kStrikes) {
            _family = other;
            _stage = Stage::kSteal;
        } else {
            goOn();
        }
        break;
    case Stage::kSteal:
        if (!given)
            _family = other;
        _stage = Stage::kOver;
        break;
    case Stage::kRing:
    case Stage::kChoice:
    case Stage::kOver:
        break;
    }
    return given ? Verdict::kRight : Verdict::kWrong;
}

void Round::choose(bool play) {
    if (!play)
        _family = 1 - _family;
    goOn();
}

// The next member's turn at the board; there's none if the face-off has cleared it.
void Round::goOn() {
    _stage = cleared() ? Stage::kOver : Stage::kBoard;
    _member = (_member + 1) % kPeoplePerFamily;
}

} // namespace reluva::familyfeud
