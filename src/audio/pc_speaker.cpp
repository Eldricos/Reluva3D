// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/pc_speaker.h"

#include <algorithm>
#include <utility>

namespace reluva::audio {

namespace {

// How far the wave goes from the middle: a quarter of the way, as a square
// wave sounds much louder than other sounds that reach as far.
constexpr int64_t kLevel = 8192;

} // namespace

void PCSpeaker::play(std::vector<Note> notes, bool repeat) {
    const std::lock_guard lock(_mutex);
    _notes = std::move(notes);
    _next = 0;
    // A tune of no length would never get to its end.
    _repeat = repeat && std::any_of(_notes.begin(), _notes.end(), [](const Note &note) { return note.length > 0; });
    _divisor = 0;
    startNote();
}

void PCSpeaker::stop() {
    const std::lock_guard lock(_mutex);
    _notes.clear();
    _playing = false;
}

bool PCSpeaker::playing() const {
    const std::lock_guard lock(_mutex);
    return _playing;
}

// A note after another begins once the half of the wave that's playing is
// done, as a new count given to the timer does; after silence, with a new wave.
void PCSpeaker::startNote() {
    do {
        if (_next == _notes.size() && _repeat)
            _next = 0;
        _playing = _next < _notes.size();
        if (!_playing)
            return;
        const Note &note = _notes[_next++];
        if (_divisor == 0) {
            _high = false;
            _halfLeft = 0;
        }
        _divisor = note.divisor;
        _noteLeft = int64_t(note.length) * _rate;
    } while (_noteLeft == 0);
}

void PCSpeaker::read(int16_t *out, int frames, int rate) {
    const std::lock_guard lock(_mutex);
    if (rate > 0 && rate != _rate) {
        _noteLeft = _noteLeft * rate / _rate;
        _halfLeft = _halfLeft * rate / _rate;
        _rate = rate;
    }
    for (int i = 0; i < frames; ++i) {
        // A sample is the wave's average over its time: the edges fall
        // between samples, and rounding them to one would sound out of tune.
        int64_t left = kClock;
        int64_t sum = 0;
        while (left > 0 && _playing) {
            if (_noteLeft == 0) {
                startNote();
                continue;
            }
            if (_divisor != 0 && _halfLeft == 0) {
                _high = !_high;
                // An odd count's extra one is in the high half.
                _halfLeft = int64_t(_high ? (_divisor + 1) / 2 : _divisor / 2) * _rate;
                continue;
            }
            const int64_t step = std::min({left, _noteLeft, _divisor != 0 ? _halfLeft : left});
            if (_divisor != 0) {
                sum += _high ? step : -step;
                _halfLeft -= step;
            }
            _noteLeft -= step;
            left -= step;
        }
        const auto sample = int16_t(sum * kLevel / kClock);
        out[2 * i] = sample;
        out[2 * i + 1] = sample;
    }
}

} // namespace reluva::audio
