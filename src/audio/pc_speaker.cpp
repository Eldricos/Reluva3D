// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/pc_speaker.h"

#include <algorithm>

namespace reluva::audio {

namespace {

constexpr int kTimeBits = 32;
constexpr int64_t kSecond = int64_t(PcSpeaker::kClock) << kTimeBits;

} // namespace

PcSpeaker::PcSpeaker(int stepsPerSecond) : _stepTime(kSecond / std::max(stepsPerSecond, 1)), _mostSteps(1) {
}

void PcSpeaker::step(const SpeakerTone &tone) {
    const std::lock_guard lock(_mutex);
    _steps.push_back(tone);
    while (_steps.size() > _mostSteps)
        _steps.pop_front();
}

// Each sample is the wave's average over the time it stands for. The wave
// taken at one moment of each would add notes that aren't in it, as its
// steps seldom fall on a sample.
void PcSpeaker::read(int16_t *out, int frames, int rate) {
    constexpr Time kLevel = 8000; // of 32,767: a square wave is loud
    constexpr Time kSpare = kSecond / 20;
    const std::lock_guard lock(_mutex);
    const Time frame = kSecond / std::max(rate, 1);
    // A game that was held up sends the steps it missed all at once, and
    // what's still waiting then is heard late from there on. Some of that is
    // needed, as the output asks for more than a step at a time.
    _mostSteps = size_t((frames * frame + kSpare) / _stepTime) + 1;
    for (int i = 0; i < frames; ++i) {
        const auto sample = int16_t(play(frame) / (frame / kLevel));
        out[2 * i] = sample;
        out[2 * i + 1] = sample;
    }
}

// Goes on by so much, and returns for how much longer the wave was high than
// low. A step whose next is late goes on, as the speaker would, but not for
// ever: a game that has stopped isn't to drone.
PcSpeaker::Time PcSpeaker::play(Time time) {
    constexpr Time kLongestLate = kSecond / 4;
    Time higher = 0;
    while (time > 0) {
        if (_stepLeft == 0 && !_steps.empty())
            startStep();
        Time part = _stepLeft > 0 ? std::min(time, _stepLeft) : time;
        if (_tone.isOn) {
            part = std::min(part, _halfLeft);
            higher += _isHigh ? part : -part;
            _halfLeft -= part;
            if (_halfLeft == 0)
                startHalf(!_isHigh);
        }
        time -= part;
        if (_stepLeft > 0) {
            _stepLeft -= part;
        } else {
            _late = std::min(_late + part, kLongestLate);
            _tone.isOn = _tone.isOn && _late < kLongestLate;
        }
    }
    return higher;
}

// The wave begins anew, and high, when the speaker is turned on. If it was
// on already, another divisor counts from the end of the half that's under
// way (the 82C54's data sheet, mode 3).
void PcSpeaker::startStep() {
    const bool wasOn = _tone.isOn;
    _tone = _steps.front();
    _steps.pop_front();
    _stepLeft = _stepTime;
    _late = 0;
    if (_tone.isOn && !wasOn)
        startHalf(true);
}

// Of an odd divisor the high half has one clock more.
void PcSpeaker::startHalf(bool isHigh) {
    constexpr int kLongest = 0x10000;
    const int divisor = _tone.divisor == 0 ? kLongest : _tone.divisor;
    _isHigh = isHigh;
    _halfLeft = Time((divisor + (isHigh ? 1 : 0)) / 2) << kTimeBits;
}

} // namespace reluva::audio
