// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/reverb.h"

#include <algorithm>
#include <cmath>

namespace reluva::audio {

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kSpeedOfSound = 343.0f; // m/s
// The lines' lengths as parts of the room's mean free path, spread and
// no two in a simple ratio, so their echoes don't line up.
constexpr std::array<float, 8> kLineRatios = {0.62f, 0.73f, 0.84f, 0.95f, 1.06f, 1.18f, 1.31f, 1.45f};
// The reflections' taps after the first, as parts of the time sound takes
// to cross the room.
constexpr std::array<float, 4> kReflectionSpread = {0.0f, 0.3f, 0.55f, 0.8f};
constexpr float kMaxSize = 100.0f;    // EAX's largest room, m
constexpr float kMaxPreDelay = 0.75f; // s: the reflections' and reverb's longest delays, and the spread

// The mean distance between reflections in a cube of that side (4V/S).
float meanFreePath(float size) {
    return size * 2.0f / 3.0f;
}

} // namespace

float millibelGain(float mB) {
    return mB <= -10000.0f ? 0.0f : std::pow(10.0f, mB / 2000.0f);
}

void TwoBand::setCutoff(float hz, int rate) {
    const float w = 2.0f * kPi * std::clamp(hz, 1.0f, float(rate) * 0.45f) / float(rate);
    a = 1.0f - std::exp(-w);
}

float Reverb::Allpass::process(float in) {
    const float delayed = buffer[pos];
    const float v = in - gain * delayed;
    buffer[pos] = v;
    pos = (pos + 1) % buffer.size();
    return delayed + gain * v;
}

Reverb::Reverb(int rate) : _rate(std::max(rate, 1)) {
    _pre.assign(size_t(kMaxPreDelay * float(_rate)) + 2, 0.0f);
    const float longest = meanFreePath(kMaxSize) / kSpeedOfSound * kLineRatios.back();
    for (Line &l : _lines)
        l.buffer.assign(size_t(longest * float(_rate)) + 2, 0.0f);
    // About 5 ms and 1.7 ms: short enough not to be heard as echoes.
    _diffusers[0].buffer.assign(size_t(0.0051f * float(_rate)) + 1, 0.0f);
    _diffusers[1].buffer.assign(size_t(0.0017f * float(_rate)) + 1, 0.0f);
}

void Reverb::set(const ReverbSettings &settings) {
    _settings = settings;
    _changed = true;
}

void Reverb::clear() {
    std::fill(_pre.begin(), _pre.end(), 0.0f);
    for (Line &l : _lines) {
        std::fill(l.buffer.begin(), l.buffer.end(), 0.0f);
        l.dampState = 0;
    }
    for (Allpass &d : _diffusers)
        std::fill(d.buffer.begin(), d.buffer.end(), 0.0f);
    _inHigh.state = _inLow.state = 0;
}

void Reverb::configure() {
    const ReverbSettings &s = _settings;
    const float rate = float(_rate);
    const float size = std::clamp(s.environmentSize, 1.0f, kMaxSize);
    _inHigh.setCutoff(s.hfReference, _rate);
    _inLow.setCutoff(s.lfReference, _rate);
    _roomGain = millibelGain(float(s.room));
    _reflectionsGain = millibelGain(float(s.reflections)) * 0.5f; // four taps, two a side

    const float crossing = size / kSpeedOfSound;
    const float maxDelay = float(_pre.size() - 2) / rate;
    for (size_t i = 0; i < _reflectionTaps.size(); ++i) {
        const float t = std::min(std::max(s.reflectionsDelay, 0.0f) + crossing * kReflectionSpread[i], maxDelay);
        _reflectionTaps[i] = size_t(t * rate) + 1;
    }
    _lateTap =
        size_t(std::min(std::max(s.reflectionsDelay, 0.0f) + std::max(s.reverbDelay, 0.0f), maxDelay) * rate) + 1;

    const float diffusion = std::clamp(s.diffusion, 0.0f, 1.0f);
    for (Allpass &d : _diffusers)
        d.gain = 0.7f * diffusion;

    // Each line loses 60 dB over the decay time: its low end over the LF
    // ratio's, its gain at the HF reference over the HF ratio's.
    const float decay = std::max(s.decayTime, 0.1f);
    const float w = 2.0f * kPi * std::clamp(s.hfReference, 1.0f, rate * 0.45f) / rate;
    const float c = std::cos(w);
    float energy = 0;
    const float path = meanFreePath(size) / kSpeedOfSound;
    for (size_t i = 0; i < _lines.size(); ++i) {
        Line &l = _lines[i];
        l.length = std::clamp<size_t>(size_t(path * kLineRatios[i] * rate), 1, l.buffer.size() - 1);
        const float seconds = float(l.length) / rate;
        const float low = std::pow(10.0f, -3.0f * seconds / (decay * std::max(s.decayLFRatio, 0.1f)));
        const float high = std::pow(10.0f, -3.0f * seconds / (decay * std::max(s.decayHFRatio, 0.1f)));
        // A one-pole low-pass, b / (1 - a z^-1), with that gain at 0 Hz
        // and at the HF reference: a solves r^2 |1 - a e^-jw|^2 = (1 - a)^2
        // for r = high / low; with highs decaying no faster, none.
        const float r = std::min(high / low, 1.0f);
        float a = 0;
        if (r < 1.0f) {
            const float qa = r * r - 1.0f;
            const float qb = 2.0f - 2.0f * r * r * c;
            const float root = std::sqrt(std::max(qb * qb - 4.0f * qa * qa, 0.0f));
            const float a1 = (-qb + root) / (2.0f * qa);
            const float a2 = (-qb - root) / (2.0f * qa);
            a = a1 >= 0.0f && a1 < 1.0f ? a1 : a2;
            a = std::clamp(a, 0.0f, 0.999f);
        }
        l.dampA = a;
        l.dampB = low * (1.0f - a);
        energy += low * low;
    }
    // What a single impulse gives as it dies away (1 / (1 - g^2), the
    // lines' mean), taken back out.
    const float mean = energy / float(_lines.size());
    _lateGain = millibelGain(float(s.reverb)) * std::sqrt(std::max(1.0f - mean, 0.0f)) / std::sqrt(8.0f);
    _changed = false;
}

void Reverb::process(const float *send, float *out, int frames) {
    if (_changed)
        configure();
    const float roomHF = millibelGain(float(_settings.roomHF));
    const float roomLF = millibelGain(float(_settings.roomLF));
    const size_t preSize = _pre.size();
    auto pre = [&](size_t back) { return _pre[(_prePos + preSize - back) % preSize]; };
    const float inScale = 1.0f / std::sqrt(8.0f);
    for (int i = 0; i < frames; ++i) {
        float in = _inHigh.process(send[i], 1.0f, roomHF);
        in = _inLow.process(in, roomLF, 1.0f) * _roomGain;
        _pre[_prePos] = in;
        _prePos = (_prePos + 1) % preSize;

        const float left = (pre(_reflectionTaps[0]) + pre(_reflectionTaps[2])) * _reflectionsGain;
        const float right = (pre(_reflectionTaps[1]) + pre(_reflectionTaps[3])) * _reflectionsGain;

        float late = pre(_lateTap);
        for (Allpass &d : _diffusers)
            late = d.process(late);

        std::array<float, 8> y;
        for (size_t j = 0; j < _lines.size(); ++j) {
            Line &l = _lines[j];
            l.dampState = l.dampB * l.read() + l.dampA * l.dampState;
            y[j] = l.dampState;
        }
        // y through an 8 x 8 Hadamard matrix, made orthogonal.
        std::array<float, 8> m = y;
        for (size_t h = 1; h < 8; h *= 2)
            for (size_t j = 0; j < 8; j += h * 2)
                for (size_t k = j; k < j + h; ++k) {
                    const float x = m[k];
                    const float z = m[k + h];
                    m[k] = x + z;
                    m[k + h] = x - z;
                }
        for (size_t j = 0; j < _lines.size(); ++j)
            _lines[j].write(m[j] * inScale + late * ((j & 1) ? -inScale : inScale));

        const float lateL = (y[0] - y[2] + y[4] - y[6]) * _lateGain;
        const float lateR = (y[1] - y[3] + y[5] - y[7]) * _lateGain;
        out[2 * i] += left + lateL;
        out[2 * i + 1] += right + lateR;
    }
}

} // namespace reluva::audio
