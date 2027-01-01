// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/picture_adjust.h"

#include "common/maths.h"

#include <algorithm>

namespace reluva {

namespace {

using Vision = DisplayOptions::ColourVision;
using Matrix = std::array<float, 9>;

// sRGB's curve, as the post stage's toLinear and toEncoded.
float toLinear(float v) {
    return v < 0.04045f ? v / 12.92f : maths::pow((v + 0.055f) / 1.055f, 2.4f);
}
float toEncoded(float l) {
    l = std::clamp(l, 0.0f, 1.0f);
    return l < 0.0031308f ? l * 12.92f : 1.055f * maths::pow(l, 1.0f / 2.4f) - 0.055f;
}

Matrix times(const Matrix &a, const Matrix &b) {
    Matrix m{};
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            for (int k = 0; k < 3; ++k)
                m[size_t(r * 3 + c)] += a[size_t(r * 3 + k)] * b[size_t(k * 3 + c)];
    return m;
}

constexpr Matrix kIdentity{1, 0, 0, 0, 1, 0, 0, 0, 1};

// Machado, Oliveira and Fernandes' (2009) at severity 1.0, dichromacy, from
// their published table.
constexpr Matrix kProtan{0.152286f, 1.052583f,  -0.204868f, 0.114503f, 0.786281f,
                         0.099216f, -0.003882f, -0.048116f, 1.051998f};
constexpr Matrix kDeutan{0.367322f, 0.860646f,  -0.227968f, 0.280085f, 0.672501f,
                         0.047413f, -0.011820f, 0.042940f,  0.968881f};
constexpr Matrix kTritan{1.255528f, -0.076749f, -0.178779f, -0.078411f, 0.930809f,
                         0.147602f, 0.004733f,  0.691367f,  0.303900f};

// A correction adds back what the simulation loses, moved: red's loss into
// green and blue, or blue's into red and green (daltonization).
Matrix corrected(const Matrix &simulation, const Matrix &shift) {
    Matrix lost{};
    for (size_t i = 0; i < 9; ++i)
        lost[i] = kIdentity[i] - simulation[i];
    const Matrix moved = times(shift, lost);
    Matrix m{};
    for (size_t i = 0; i < 9; ++i)
        m[i] = kIdentity[i] + moved[i];
    return m;
}

constexpr Matrix kRedShift{0, 0, 0, 0.7f, 1, 0, 0.7f, 0, 1};
constexpr Matrix kBlueShift{1, 0, 0.7f, 0, 1, 0.7f, 0, 0, 0};

} // namespace

DisplayOptions::ColourVision colourVisionFromSetting(const std::string &value) {
    static const std::pair<const char *, Vision> kNames[] = {{"protanopia", Vision::kProtanopia},
                                                             {"deuteranopia", Vision::kDeuteranopia},
                                                             {"tritanopia", Vision::kTritanopia},
                                                             {"show-protanopia", Vision::kShowProtanopia},
                                                             {"show-deuteranopia", Vision::kShowDeuteranopia},
                                                             {"show-tritanopia", Vision::kShowTritanopia}};
    for (const auto &[name, vision] : kNames)
        if (value == name)
            return vision;
    return Vision::kOff;
}

std::array<float, 9> colourVisionMatrix(DisplayOptions::ColourVision vision) {
    switch (vision) {
    case Vision::kOff:
        break;
    case Vision::kShowProtanopia:
        return kProtan;
    case Vision::kShowDeuteranopia:
        return kDeutan;
    case Vision::kShowTritanopia:
        return kTritan;
    case Vision::kProtanopia:
        return corrected(kProtan, kRedShift);
    case Vision::kDeuteranopia:
        return corrected(kDeutan, kRedShift);
    case Vision::kTritanopia:
        return corrected(kTritan, kBlueShift);
    }
    return kIdentity;
}

PictureAdjustment::PictureAdjustment(const DisplayOptions &options) {
    _matrix = options.colourVision != Vision::kOff;
    _none = !_matrix && options.brightness == 100 && options.contrast == 100;
    if (_none)
        return;
    // As the post stage: contrast about middle grey (0.5 as a value), then
    // brightness a factor on the light.
    const float mid = 0.214f;
    const float gain = float(options.brightness) / 100.0f;
    const float power = float(options.contrast) / 100.0f;
    for (int v = 0; v < 256; ++v) {
        const float light = gain * mid * maths::pow(toLinear(float(v) / 255.0f) / mid, power);
        _light[size_t(v)] = light;
        _value[size_t(v)] = uint8_t(std::lround(toEncoded(light) * 255.0f));
    }
    if (!_matrix)
        return;
    _vision = colourVisionMatrix(options.colourVision);
    _encoded.resize(65536);
    for (size_t i = 0; i < _encoded.size(); ++i)
        _encoded[i] = uint8_t(std::lround(toEncoded(float(i) / 65535.0f) * 255.0f));
}

Color PictureAdjustment::apply(Color c) const {
    if (_none)
        return c;
    if (!_matrix)
        return {_value[c.r], _value[c.g], _value[c.b]};
    const float in[3] = {_light[c.r], _light[c.g], _light[c.b]};
    uint8_t out[3];
    for (int r = 0; r < 3; ++r) {
        const float l =
            _vision[size_t(r * 3)] * in[0] + _vision[size_t(r * 3 + 1)] * in[1] + _vision[size_t(r * 3 + 2)] * in[2];
        out[r] = _encoded[size_t(std::lround(std::clamp(l, 0.0f, 1.0f) * 65535.0f))];
    }
    return {out[0], out[1], out[2]};
}

void PictureAdjustment::applyRgba(uint8_t *pixels, size_t count) const {
    if (_none)
        return;
    for (size_t i = 0; i < count; ++i, pixels += 4) {
        const Color c = apply({pixels[0], pixels[1], pixels[2]});
        pixels[0] = c.r;
        pixels[1] = c.g;
        pixels[2] = c.b;
    }
}

} // namespace reluva
