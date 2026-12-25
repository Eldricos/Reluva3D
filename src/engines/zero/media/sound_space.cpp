// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/media/sound_space.h"

#include "common/maths.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr float kListenerRollOff = 10;  // every listener's (0x5e3fdd)
constexpr float kSpeedOfSound = 344;    // metres a second, as is the next
constexpr float kFastestApproach = 172; // beyond it nothing's done (0x6a23b8)
constexpr float kNearest = 0.001f;      // metres; nearer it has no direction

gfx::Vec3 between(const gfx::Vec3 &from, const gfx::Vec3 &to) {
    return {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
}

} // namespace

SoundRange SoundPlace::rangeOf(SoundRange range) const {
    range.minimum = minimum.value_or(range.minimum);
    range.maximum = maximum.value_or(range.maximum);
    range.mute = mute.value_or(range.mute);
    return range;
}

// By 0x5e87f0.
float gainAt(const SoundRange &range, float distance) {
    const float steep = range.rollOff * kListenerRollOff;
    if (distance < range.rollInDistance)
        return distance / (range.rollInDistance + steep * (range.rollInDistance - distance));
    if (distance <= range.minimum)
        return 1;
    if (distance >= range.mute || distance >= range.maximum)
        return 0;
    const float beyond = distance - range.minimum;
    const float whole = range.maximum - range.minimum;
    return (whole - beyond) / (whole + steep * beyond);
}

// By 0x5e8990, for two loudspeakers.
SpeakerGains speakersFor(const SoundListener &listener, const gfx::Vec3 &position) {
    const gfx::Vec3 to = between(listener.position, position);
    const float distance = maths::hypot(to[0], to[1], to[2]);
    if (distance < kNearest)
        return {0.5f, 0.5f};
    const float across = (to[0] * listener.right[0] + to[1] * listener.right[1] + to[2] * listener.right[2]) / distance;
    const float right = std::clamp(0.5f + 0.5f * across, 0.0f, 1.0f);
    return {1 - right, right};
}

// By 0x5f2c10.
SpeakerGains speakersFor(float pan) {
    pan = std::clamp(pan, -1.0f, 1.0f);
    return {std::min(1.0f, 1 - pan), std::min(1.0f, 1 + pan)};
}

// By 0x5e84c0: how much nearer it has come in a second.
float dopplerOf(const SoundListener &listener, const SoundPlace &place) {
    const gfx::Vec3 now = between(listener.position, place.position);
    const gfx::Vec3 moved = between(listener.velocity, place.velocity);
    const float before = maths::hypot(now[0] - moved[0], now[1] - moved[1], now[2] - moved[2]);
    const float nearer = before - maths::hypot(now[0], now[1], now[2]);
    return nearer < kFastestApproach ? (kSpeedOfSound + nearer) / kSpeedOfSound : 1;
}

} // namespace reluva::zero
