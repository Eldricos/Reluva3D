// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/gsm.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::audio {

namespace {

// The standard's arithmetic: 16-bit fractions of 32768, saturating.
int16_t clamp16(int value) {
    return int16_t(std::clamp(value, -32768, 32767));
}
int multiply(int a, int b) {
    return (a * b + 16384) >> 15;
}

// How each log area ratio was scaled and moved (tables 4.1 and 4.2).
struct RatioScale {
    int least;
    int offset;
    int inverse;
};
constexpr RatioScale kRatioScales[8] = {
    {-32, 0, 13107}, {-32, 0, 13107},    {-16, 2048, 13107}, {-16, -2560, 13107},
    {-8, 94, 19223}, {-8, -1792, 17476}, {-4, -341, 31454},  {-4, -1144, 29708},
};

constexpr int kGains[4] = {3277, 11469, 21299, 32767}; // table 4.3b

// A log area ratio back to the filter's reflection coefficient, in three
// straight pieces (4.2.9.2).
int16_t toCoefficient(int16_t ratio) {
    const int size = std::abs(int(ratio));
    int out = 0;
    if (size < 11059)
        out = size * 2;
    else if (size < 20070)
        out = size + 11059;
    else
        out = std::min((size >> 2) + 26112, 32767);
    return int16_t(ratio < 0 ? -out : out);
}

// A pulse's size from its 3 bits and the subframe's peak, whose top bits
// are an exponent and low ones a fraction (4.2.15 and 4.2.16).
int pulseSize(int pulse, int peak) {
    int exponent = peak > 15 ? (peak >> 3) - 1 : 0;
    int mantissa = peak - exponent * 8;
    if (mantissa == 0) {
        exponent = -4;
        mantissa = 7;
    } else {
        while (mantissa <= 7) {
            mantissa = mantissa * 2 + 1;
            --exponent;
        }
        mantissa -= 8;
    }
    const int factor = 18431 + mantissa * 2048; // table 4.6
    const int shift = 6 - exponent;
    const int rounding = shift > 0 ? 1 << (shift - 1) : 0; // the largest peaks shift by nothing
    return (multiply(factor, (pulse * 2 - 7) * 4096) + rounding) >> shift;
}

} // namespace

// The short-term synthesis filter, a lattice of 8 (4.2.10).
void GsmDecoder::filter(const std::array<int16_t, 8> &ratios, std::span<int16_t> samples) {
    std::array<int16_t, 8> coefficients{};
    std::transform(ratios.begin(), ratios.end(), coefficients.begin(), toCoefficient);
    for (int16_t &sample : samples) {
        int16_t value = sample;
        for (size_t i = 8; i-- > 0;) {
            value = clamp16(value - multiply(coefficients[i], _lattice[i]));
            _lattice[i + 1] = clamp16(_lattice[i] + multiply(coefficients[i], value));
        }
        _lattice[0] = value;
        sample = value;
    }
}

void GsmDecoder::decode(const Frame &frame, std::span<int16_t, kFrameSamples> out) {
    constexpr size_t kPast = 120;
    constexpr size_t kPart = 40;
    for (size_t part = 0; part < 4; ++part) {
        const Subframe &sub = frame.subframes[part];
        if (sub.lag >= 40 && sub.lag <= 120)
            _lag = sub.lag; // one out of range keeps the last (4.3.2)
        for (size_t i = 0; i < kPart; ++i)
            _excitation[kPast + i] = clamp16(multiply(kGains[sub.gain], _excitation[kPast + i - size_t(_lag)]));
        for (size_t i = 0; i < sub.pulses.size(); ++i) {
            int16_t &at = _excitation[kPast + size_t(sub.grid) + i * 3];
            at = clamp16(at + pulseSize(sub.pulses[i], sub.peak));
        }
        std::copy_n(_excitation.begin() + kPast, kPart, out.begin() + std::ptrdiff_t(part * kPart));
        std::copy(_excitation.begin() + kPart, _excitation.end(), _excitation.begin());
    }

    std::array<int16_t, 8> ratios{};
    for (size_t i = 0; i < 8; ++i) {
        const RatioScale &scale = kRatioScales[i];
        ratios[i] = clamp16(2 * multiply(scale.inverse, (frame.ratios[i] + scale.least) * 1024 - scale.offset * 2));
    }
    // The ratios slide from the last frame's over the first 40 samples (4.2.9.1).
    const auto mixed = [&](int lastQuarters) {
        std::array<int16_t, 8> mix{};
        for (size_t i = 0; i < 8; ++i) {
            const int last = _lastRatios[i];
            const int next = ratios[i];
            mix[i] = int16_t(lastQuarters == 2 ? (last >> 1) + (next >> 1)
                                               : (last >> 2) + (next >> 2) + ((lastQuarters == 3 ? last : next) >> 1));
        }
        return mix;
    };
    filter(mixed(3), out.subspan(0, 13));
    filter(mixed(2), out.subspan(13, 14));
    filter(mixed(1), out.subspan(27, 13));
    filter(ratios, out.subspan(40));
    _lastRatios = ratios;

    for (int16_t &sample : out) {
        _emphasis = clamp16(sample + multiply(_emphasis, 28180));
        sample = int16_t(clamp16(_emphasis * 2) & ~7);
    }
}

} // namespace reluva::audio
