// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/a3d_echoes.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>

namespace reluva::x86 {

namespace {

constexpr double kTwoPi = 2 * 3.14159265358979323846;
// Where the high frequencies start. A3D's guide gives none; this is about
// where a wall or a carpet starts to take more off.
constexpr double kHighHz = 2000;
// How long a change takes to be most of the way there.
constexpr double kGainSeconds = 0.02;
constexpr double kDelaySeconds = 0.1;
constexpr double kSilent = 1e-4;

double following(double seconds, int rate) {
    return 1 - maths::exp(-1 / (seconds * rate));
}

} // namespace

A3dTone::A3dTone(int rate) : _follow(1 - maths::exp(-kTwoPi * kHighHz / rate)) {
}

double A3dTone::pass(double sample, double high) {
    _low += _follow * (sample - _low);
    return high >= 1 ? sample : _low + (sample - _low) * high;
}

A3dEchoes::A3dEchoes(int rate) : _rate(std::max(rate, 1)), _kept(size_t(kLongest * _rate) + 2) {
}

void A3dEchoes::set(const std::vector<Echo> &echoes) {
    for (Voice &v : _voices)
        v.wanted.gain = 0;
    for (const Echo &e : echoes) {
        auto it = std::find_if(_voices.begin(), _voices.end(), [&](const Voice &v) { return v.now.tag == e.tag; });
        if (it == _voices.end()) {
            it = _voices.insert(it, {e, e, A3dTone(_rate)});
            // One that comes up while the sound plays fades in.
            if (_started)
                it->now.gain = 0;
        }
        it->wanted = e;
        it->wanted.delay = std::clamp(e.delay, 0.0, kLongest);
    }
    _voices.erase(std::remove_if(_voices.begin(), _voices.end(),
                                 [](const Voice &v) { return v.wanted.gain <= 0 && v.now.gain < kSilent; }),
                  _voices.end());
}

std::vector<int16_t> A3dEchoes::pass(const int16_t *samples, size_t count, int channels) {
    const double gainStep = following(kGainSeconds, _rate);
    const double delayStep = following(kDelaySeconds, _rate);
    std::vector<int16_t> out(2 * count);
    _started = _started || count;
    for (size_t i = 0; i < count; ++i) {
        const int16_t *at = samples + i * size_t(channels);
        _kept[_next] = channels == 2 ? float(at[0] + at[1]) / 2 : float(at[0]);
        double left = 0;
        double right = 0;
        for (Voice &v : _voices) {
            v.now.gain += gainStep * (v.wanted.gain - v.now.gain);
            v.now.high += gainStep * (v.wanted.high - v.now.high);
            v.now.side += gainStep * (v.wanted.side - v.now.side);
            v.now.delay += delayStep * (v.wanted.delay - v.now.delay);
            const double back = std::clamp(v.now.delay, 0.0, kLongest) * _rate;
            const auto whole = size_t(back);
            const double part = back - double(whole);
            const size_t size = _kept.size();
            const double a = double(_kept[(_next + size - whole) % size]);
            const double b = double(_kept[(_next + size - whole - 1) % size]);
            const double heard = v.tone.pass(a + (b - a) * part, v.now.high) * v.now.gain;
            left += heard * std::min(1.0, 1 - v.now.side);
            right += heard * std::min(1.0, 1 + v.now.side);
        }
        out[2 * i] = int16_t(std::clamp(left, -32768.0, 32767.0));
        out[2 * i + 1] = int16_t(std::clamp(right, -32768.0, 32767.0));
        _next = (_next + 1) % _kept.size();
    }
    return out;
}

size_t A3dEchoes::tail() const {
    double longest = 0;
    for (const Voice &v : _voices)
        longest = std::max({longest, v.now.delay, v.wanted.delay});
    return _voices.empty() ? 0 : size_t(std::min(longest, kLongest) * _rate) + 1;
}

} // namespace reluva::x86
