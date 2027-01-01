// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include <optional>
#include <string>

namespace reluva::audio {

/**
 * How a sound is heard between its samples when it's played at another
 * rate (the player's settings::kResampling). See docs/common/audio/mixer.md.
 */
enum class Resampling {
    kNearest, ///< the sample before: as some cards and drivers did, harsh above the original rate
    kLinear,  ///< a straight line between two samples
    kCubic,   ///< a Catmull-Rom curve through four, duller alias tones than a line's
};

/**
 * A setting's value: "nearest", "linear" or "cubic"; none, for each
 * sound's own way, for "default" and anything else.
 */
std::optional<Resampling> resamplingFromSetting(const std::string &value);

/**
 * The sound at `t` (0 to 1) between `b` and `c`, where `a` is the sample
 * before `b` and `d` the one after `c`.
 */
inline double interpolate(Resampling kind, double a, double b, double c, double d, double t) {
    switch (kind) {
    case Resampling::kNearest:
        return b;
    case Resampling::kCubic:
        // Keys' cubic convolution at a = -1/2 (Catmull-Rom): through b and
        // c, with their slopes half the differences across them.
        return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    case Resampling::kLinear:
        break;
    }
    return b + (c - b) * t;
}

} // namespace reluva::audio
