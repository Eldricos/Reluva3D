// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/content/palette.h"

#include <algorithm>

namespace reluva::strata {

namespace {

// Each ramp's colour at full strength: shades 0-10 darken it to near
// black, 11-15 lighten it towards white.
constexpr Color kRampBase[kRamps] = {
    {128, 128, 128}, // gray (built separately)
    {120, 80, 48},   // brown
    {176, 150, 110}, // tan
    {176, 32, 24},   // red
    {216, 112, 32},  // orange
    {216, 192, 48},  // yellow
    {48, 150, 56},   // green
    {120, 124, 60},  // olive
    {40, 140, 140},  // teal
    {64, 112, 200},  // blue
    {56, 64, 110},   // navy
    {120, 56, 150},  // purple
    {200, 80, 140},  // pink
    {200, 140, 110}, // flesh
    {150, 70, 40},   // rust
    {0, 0, 0},       // glow (listed below)
};

constexpr Color kGlowColors[16] = {
    {255, 255, 255}, {255, 248, 176}, {255, 224, 64}, {255, 160, 32}, {255, 96, 24},   {255, 32, 24},
    {176, 16, 16},   {176, 255, 176}, {64, 232, 64},  {96, 255, 255}, {176, 208, 255}, {64, 112, 255},
    {255, 64, 255},  {255, 232, 120}, {255, 136, 24}, {216, 56, 8},
};

int distance(Color a, Color b) {
    const int dr = int(a.r) - int(b.r);
    const int dg = int(a.g) - int(b.g);
    const int db = int(a.b) - int(b.b);
    // Weighted roughly as the eye weighs them.
    return 3 * dr * dr + 4 * dg * dg + 2 * db * db;
}

uint8_t channel(float v) {
    return uint8_t(std::clamp(int(v + 0.5f), 0, 255));
}

} // namespace

Palette::Palette() {
    for (int r = 0; r < kRamps; ++r) {
        for (int s = 0; s < 16; ++s) {
            Color c;
            if (r == kGlow) {
                c = kGlowColors[s];
            } else if (r == kGray) {
                // Index 1 is black, 15 white.
                const float v = s <= 1 ? 0 : float(s - 1) / 14 * 255;
                c = {channel(v), channel(v), channel(v)};
            } else {
                const Color base = kRampBase[r];
                if (s <= 10) {
                    const float f = float(s + 1) / 11;
                    c = {channel(base.r * f), channel(base.g * f), channel(base.b * f)};
                } else {
                    const float f = float(s - 10) / 6 * 0.75f;
                    c = {channel(base.r + (255 - base.r) * f), channel(base.g + (255 - base.g) * f),
                         channel(base.b + (255 - base.b) * f)};
                }
            }
            _colors[size_t(r * 16 + s)] = c;
        }
    }
    _colors[kTransparent] = {0, 0, 0};

    for (int level = 0; level < kLightLevels; ++level) {
        const float f = float(level) / (kLightLevels - 1);
        auto &map = _colormaps[size_t(level)];
        map[kTransparent] = kTransparent;
        for (int i = 1; i < 256; ++i) {
            if (i >= kFullbright) {
                map[size_t(i)] = uint8_t(i);
                continue;
            }
            const Color c = _colors[size_t(i)];
            map[size_t(i)] = nearest({channel(c.r * f), channel(c.g * f), channel(c.b * f)});
        }
    }
}

uint8_t Palette::nearest(Color c, bool glowing) const {
    int best = 1;
    int bestDistance = 1 << 30;
    const int end = glowing ? 256 : kFullbright;
    for (int i = 1; i < end; ++i) {
        const int d = distance(c, _colors[size_t(i)]);
        if (d < bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return uint8_t(best);
}

uint8_t Palette::quantize(Color c) const {
    if (_cube.empty()) {
        _cube.resize(32 * 32 * 32);
        for (int r = 0; r < 32; ++r)
            for (int g = 0; g < 32; ++g)
                for (int b = 0; b < 32; ++b)
                    _cube[size_t((r * 32 + g) * 32 + b)] =
                        nearest({uint8_t(r * 8 + 4), uint8_t(g * 8 + 4), uint8_t(b * 8 + 4)});
    }
    return _cube[size_t(((c.r >> 3) * 32 + (c.g >> 3)) * 32 + (c.b >> 3))];
}

void Palette::buildBlend() const {
    _blend.resize(256 * 256);
    for (int over = 0; over < 256; ++over)
        for (int under = 0; under < 256; ++under) {
            const Color a = _colors[size_t(over)];
            const Color b = _colors[size_t(under)];
            _blend[size_t(over << 8 | under)] =
                quantize({uint8_t((a.r + b.r + 1) / 2), uint8_t((a.g + b.g + 1) / 2), uint8_t((a.b + b.b + 1) / 2)});
        }
}

} // namespace reluva::strata
