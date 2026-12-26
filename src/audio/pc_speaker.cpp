// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/pc_speaker.h"

#include "common/maths.h"

#include <algorithm>
#include <numbers>

namespace reluva::audio {

namespace {

constexpr int kTimeBits = 32;
constexpr int64_t kSecond = int64_t(PcSpeaker::kClock) << kTimeBits;

} // namespace

PcSpeaker::PcSpeaker(int stepsPerSecond, bool isSmall)
    : _isSmall(isSmall), _stepTime(kSecond / std::max(stepsPerSecond, 1)), _mostSteps(1) {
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
    if (_isSmall)
        _cone.setRate(std::max(rate, 1));
    for (int i = 0; i < frames; ++i) {
        auto sample = int16_t(play(frame) / (frame / kLevel));
        if (_isSmall)
            sample = int16_t(std::clamp(_cone.pass(sample), -32767.0, 32767.0));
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

// A high pass from where such a cone resonates, below which it hardly moves
// the air, and a low pass from where it no longer follows: the bilinear
// transforms of Butterworth's, by the published figures of speakers of its
// size.
void PcSpeaker::Cone::setRate(int rate) {
    constexpr double kLowest = 450; // Hz
    constexpr double kHighest = 5000;
    if (rate == _rate)
        return;
    _rate = rate;
    const auto make = [&](double hertz, bool isHighPass) {
        const double turn = 2 * std::numbers::pi * std::min(hertz, rate * 0.45) / rate;
        const double cosine = maths::cos(turn);
        const double width = maths::sin(turn) / std::numbers::sqrt2;
        const double side = isHighPass ? 1 + cosine : 1 - cosine;
        const double whole = 1 + width;
        Filter filter;
        filter.in = {side / 2 / whole, (isHighPass ? -side : side) / whole, side / 2 / whole};
        filter.out = {-2 * cosine / whole, (1 - width) / whole};
        return filter;
    };
    _low = make(kLowest, true);
    _high = make(kHighest, false);
}

double PcSpeaker::Cone::pass(double level) {
    return _high.pass(_low.pass(level));
}

double PcSpeaker::Cone::Filter::pass(double level) {
    const double result = in[0] * level + kept[0];
    kept[0] = in[1] * level - out[0] * result + kept[1];
    kept[1] = in[2] * level - out[1] * result;
    return result;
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
