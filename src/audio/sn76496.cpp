// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/sn76496.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>

namespace reluva::audio {

namespace {

constexpr uint32_t kClocksPerStep = 16;
constexpr uint8_t kOff = 15;
constexpr uint8_t kNoiseSound = 3; // the noise, counted after the tones
constexpr uint16_t kLongestPeriod = 1024;
constexpr uint8_t kNoiseFromTone = 3;
constexpr uint8_t kWhite = 4;
constexpr uint16_t kNoiseStart = 0x4000;

// Half a wave's height at each volume, 2 dB apart: all four at their loudest just fit in 16 bits.
const std::array<int16_t, 16> &heights() {
    static const std::array<int16_t, 16> kHeights = [] {
        constexpr double kLoudest = 8191;
        std::array<int16_t, 16> made{};
        for (size_t i = 0; i < kOff; ++i)
            made[i] = int16_t(std::lround(kLoudest * maths::pow(10.0, -double(i) / 10)));
        return made;
    }();
    return kHeights;
}

} // namespace

bool SN76496::Counter::step(uint32_t period) {
    if (--left)
        return false;
    left = period;
    high = !high;
    return high;
}

void SN76496::write(uint8_t value) {
    const bool first = value & 0x80;
    if (first)
        _chosen = value >> 4 & 7;
    setData(value, first);
}

// The register chosen: a sound's period, or the noise's kind, and then its attenuation.
void SN76496::setData(uint8_t value, bool first) {
    const size_t sound = _chosen >> 1;
    if (_chosen & 1) {
        _attenuations[sound] = value & 15;
    } else if (sound == kNoiseSound) {
        _noise = value & 7;
        _shift = kNoiseStart;
    } else if (first) {
        _periods[sound] = uint16_t((_periods[sound] & 0x3f0) | (value & 15));
    } else {
        _periods[sound] = uint16_t((_periods[sound] & 15) | (value & 0x3f) << 4);
    }
}

void SN76496::step() {
    bool thirdRose = false;
    for (size_t i = 0; i < kTones; ++i)
        thirdRose = _tones[i].step(_periods[i] ? _periods[i] : kLongestPeriod);
    const uint8_t rate = _noise & 3;
    const bool rose = _noiseCounter.step(rate == kNoiseFromTone ? 1 : 16U << rate);
    if (rate == kNoiseFromTone ? thirdRose : rose) {
        // White noise takes in bits 0 and 4, as measured on a Tandy 1000; the other kind goes round.
        const uint16_t in = (_shift ^ (_noise & kWhite ? _shift >> 4 : 0)) & 1;
        _shift = uint16_t(_shift >> 1 | in << 14);
    }
    _level = 0;
    for (size_t i = 0; i < kTones; ++i)
        _level += (_tones[i].high ? 1 : -1) * heights()[_attenuations[i]];
    _level += (_shift & 1 ? 1 : -1) * heights()[_attenuations[kNoiseSound]];
}

// Each sample is the mean of the chip's output over its time, which keeps
// the square waves' highest overtones from coming back as false low notes.
void SN76496::render(int16_t *out, int frames, int rate) {
    const uint64_t stepLength = uint64_t(kClocksPerStep) * uint64_t(rate);
    for (int i = 0; i < frames; ++i) {
        int64_t sum = 0;
        for (uint64_t left = kClock; left > 0;) {
            if (_left == 0) {
                step();
                _left = stepLength;
            }
            const uint64_t part = std::min(left, _left);
            sum += int64_t(part) * _level;
            left -= part;
            _left -= part;
        }
        out[i] = int16_t(sum / int64_t(kClock));
    }
}

} // namespace reluva::audio
