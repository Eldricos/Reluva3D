// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/crt.h"

namespace reluva::crt {

void maskPeriod(DisplayOptions::Mask type, int &width, int &height) {
    switch (type) {
    case DisplayOptions::Mask::kSlot:
        width = 6;
        height = 4;
        break;
    case DisplayOptions::Mask::kShadow:
        width = 3;
        height = 2;
        break;
    default:
        width = 3;
        height = 1;
    }
}

std::array<float, 3> mask(DisplayOptions::Mask type, int x, int y, float strength) {
    const float off = 1 - strength;
    std::array<float, 3> out{off, off, off};
    int lit = x % 3;
    if (type == DisplayOptions::Mask::kShadow) {
        // Each row's triads a phosphor on from the last's: the dots of one
        // colour lie in a diagonal, as a delta-gun tube's did, to the pixel.
        lit = (x + y % 2) % 3;
    } else if (type == DisplayOptions::Mask::kSlot) {
        // A slot a window pixel high between every three, every other
        // triad's halfway down from its neighbours'.
        const int triad = x / 3;
        if ((y + (triad % 2) * 2) % 4 == 3)
            return out;
    }
    out[size_t(lit)] = 1;
    return out;
}

float bulge(int curvature) {
    // At 100 the corners are pushed a quarter out (guessed: a 1990s
    // television's look).
    return float(curvature) / 100.0f * 0.25f;
}

void warp(float bulge, float &x, float &y) {
    const float wx = x * (1 + bulge * y * y);
    const float wy = y * (1 + bulge * x * x);
    x = wx;
    y = wy;
}

void unwarp(float bulge, float &x, float &y) {
    // Fixed-point: a quarter's bulge shrinks the error six times a step.
    const float tx = x;
    const float ty = y;
    for (int i = 0; i < 24; ++i) {
        x = tx / (1 + bulge * y * y);
        y = ty / (1 + bulge * x * x);
    }
}

bool applyPreset(DisplayOptions &o, const std::string &name) {
    using Mask = DisplayOptions::Mask;
    struct Preset {
        const char *name;
        Mask type;
        int mask;
        int scanlines;
        int vignette;
        int convergence;
        DisplayOptions::DoubleScan doubleScan;
        int curvature;
        int corners;
    };
    // Reluva's own picks, to look like each to the eye (docs: guessed).
    static const Preset kPresets[] = {
        {"pc", Mask::kShadow, 25, 40, 15, 0, DisplayOptions::DoubleScan::kAuto, 10, 10},
        {"tv", Mask::kSlot, 35, 35, 35, 25, DisplayOptions::DoubleScan::kOff, 40, 30},
        {"arcade", Mask::kGrille, 40, 60, 20, 10, DisplayOptions::DoubleScan::kOff, 25, 15},
        {"lcd", Mask::kGrille, 0, 0, 0, 0, DisplayOptions::DoubleScan::kOff, 0, 0},
    };
    for (const Preset &p : kPresets)
        if (name == p.name) {
            o.maskType = p.type;
            o.mask = p.mask;
            o.scanlines = p.scanlines;
            o.vignette = p.vignette;
            o.convergence = p.convergence;
            o.doubleScan = p.doubleScan;
            o.curvature = p.curvature;
            o.corners = p.corners;
            return true;
        }
    return false;
}

int linesPerRow(const DisplayOptions &options, int pictureHeight) {
    switch (options.doubleScan) {
    case DisplayOptions::DoubleScan::kOn:
        return 2;
    case DisplayOptions::DoubleScan::kAuto:
        return pictureHeight > 0 && pictureHeight <= 240 ? 2 : 1;
    default:
        return 1;
    }
}

} // namespace reluva::crt
