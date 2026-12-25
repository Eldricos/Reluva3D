// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the timer's interrupt (0x6a1f) and what the program asks of it (0x89f0
// to 0x8a5a).

#include "engines/testdrive/game/tune_player.h"

#include <algorithm>

namespace reluva::testdrive {

void TunePlayer::setNote(int note, uint16_t divisor) {
    if (size_t(note) >= _divisors.size())
        _divisors.resize(size_t(note) + 1);
    _divisors[size_t(note)] = divisor;
}

void TunePlayer::play(const Tune &tune) {
    _tune = &tune;
    _at = 0;
    _playing = Playing::kTune;
    _isWanted = true;
}

void TunePlayer::playBehind(const Tune &tune) {
    _behind = &tune;
    if (_playing != Playing::kNothing)
        return;
    _playing = Playing::kBehind;
    _tune = &tune;
    _at = 0;
}

void TunePlayer::stopBoth() {
    _isWanted = false;
    _behind = nullptr;
}

// What's left of the note still has to pass before the next tune's first,
// as in the original (0x69df).
void TunePlayer::cut() {
    _playing = Playing::kNothing;
    _tone.isOn = false;
}

void TunePlayer::setOn(bool isOn) {
    _isOn = isOn;
    if (isOn && _behind && _playing == Playing::kNothing)
        _playing = Playing::kBehind;
}

void TunePlayer::tick() {
    if (_playing == Playing::kNothing)
        return;
    if (_ticksLeft == 0) {
        startNote();
        return;
    }
    if (_ticksLeft == _gap)
        _tone.isOn = false;
    _ticksLeft--;
}

void TunePlayer::startNote() {
    if (!_isOn || !findNote()) {
        _playing = Playing::kNothing;
        _isWanted = false;
        _tone.isOn = false;
        return;
    }
    const TuneStep &note = _tune->steps[_at++];
    constexpr int kMostShift = 16;
    _ticksLeft = note.ticks;
    _tone.isOn = note.note != 0;
    _gap = _tone.isOn && _shift != 0 ? note.ticks >> std::min(_shift, kMostShift) : 0;
    if (_tone.isOn)
        _tone.divisor = size_t(note.note) < _divisors.size() ? _divisors[size_t(note.note)] : 0;
}

// Goes on to the next step that's a note. False if there's none.
bool TunePlayer::findNote() {
    constexpr int kMostSteps = 100000; // for a damaged file, with a repeat that has no note in it
    for (int i = 0; i < kMostSteps; ++i) {
        const bool isWanted = _playing == Playing::kTune ? _isWanted : _behind != nullptr;
        if (!isWanted || _at >= _tune->steps.size()) {
            _isWanted = false;
            if (!_behind)
                return false;
            _playing = Playing::kBehind;
            _tune = _behind;
            _at = 0;
        } else if (_tune->steps[_at].kind == TuneStep::Kind::kNote) {
            return true;
        } else {
            take(_tune->steps[_at]);
        }
    }
    return false;
}

void TunePlayer::take(const TuneStep &step) {
    const auto level = size_t(step.level);
    _at++;
    switch (step.kind) {
    case TuneStep::Kind::kGap:
        _shift = step.shift;
        break;
    case TuneStep::Kind::kRepeat:
        _timesLeft[level] = step.times;
        _repeatStart[level] = _at;
        break;
    case TuneStep::Kind::kRepeatEnd:
        if (--_timesLeft[level] >= 0)
            _at = _repeatStart[level];
        break;
    case TuneStep::Kind::kLeave:
        while (_timesLeft[level] == 0 && _at < _tune->steps.size()) {
            const TuneStep &passed = _tune->steps[_at];
            if (passed.kind == TuneStep::Kind::kRepeatEnd && passed.level == step.level)
                break;
            _at++;
        }
        break;
    case TuneStep::Kind::kNote:
        break;
    }
}

} // namespace reluva::testdrive
