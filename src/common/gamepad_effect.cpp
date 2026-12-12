// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/gamepad_effect.h"

#include <algorithm>
#include <cmath>

namespace reluva {

int64_t gamepadEffectMs(const GamepadEffect &e, uint32_t iterations) {
    if (e.lengthMs < 0 || iterations == 0)
        return -1;
    return int64_t(e.delayMs) + int64_t(e.lengthMs) * iterations;
}

float gamepadEffectStrength(const GamepadEffect &e, uint32_t iterations, uint64_t ms) {
    if (ms < e.delayMs)
        return 0;
    const int64_t total = gamepadEffectMs(e, iterations);
    if (total >= 0 && int64_t(ms) >= total)
        return 0;
    // Where in this play through: the envelope starts again with each.
    uint64_t t = ms - e.delayMs;
    if (e.lengthMs > 0)
        t %= uint64_t(e.lengthMs);
    const float magnitude = std::clamp(e.magnitude, 0.0f, 1.0f);
    float level = magnitude;
    if (e.attackMs > 0 && t < e.attackMs)
        level = e.attackLevel + (magnitude - e.attackLevel) * float(t) / float(e.attackMs);
    if (e.lengthMs >= 0 && e.fadeMs > 0) {
        const uint64_t fadeStart = uint64_t(e.lengthMs) > e.fadeMs ? uint64_t(e.lengthMs) - e.fadeMs : 0;
        if (t >= fadeStart)
            level = magnitude + (e.fadeLevel - magnitude) * float(t - fadeStart) / float(e.fadeMs);
    }
    return std::clamp(std::fabs(e.offset) + std::max(level, 0.0f), 0.0f, 1.0f);
}

} // namespace reluva
