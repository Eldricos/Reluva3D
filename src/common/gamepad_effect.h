// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva {

/**
 * A force a game controller plays by itself once started
 * (System::addGamepadEffect), as DirectInput's periodic effects and SDL's
 * haptics describe one: a wave pushed from a direction for a while, faded
 * in and out by an envelope. A pad that can only rumble feels its strength
 * (gamepadEffectStrength).
 */
struct GamepadEffect {
    // kConstant: a steady push of the magnitude, not a wave.
    enum class Wave : uint8_t { kSine, kSquare, kTriangle, kSawtoothUp, kSawtoothDown, kConstant };
    Wave wave = Wave::kSine;
    float magnitude = 1;     // 0..1
    float offset = 0;        // -1..1, added to the wave
    uint16_t phase = 0;      // hundredths of a degree into the wave it starts at
    uint32_t periodMs = 100; // one wave
    int32_t lengthMs = -1;   // -1: until stopped
    uint32_t delayMs = 0;    // before it starts
    // The side the force comes from, in hundredths of a degree clockwise
    // from north (away from the player): 9000 is from the right, along +X.
    int32_t direction = 0;
    // The envelope: from attackLevel up to the magnitude over attackMs, and
    // down to fadeLevel over the last fadeMs (not when it's endless). Levels
    // 0..1.
    float attackLevel = 0;
    uint32_t attackMs = 0;
    float fadeLevel = 0;
    uint32_t fadeMs = 0;
};

// How long it lasts played `iterations` times (0: for ever), from when
// it's started, its delay included; -1 for ever.
int64_t gamepadEffectMs(const GamepadEffect &e, uint32_t iterations);

// How strongly it pushes `ms` after it was started, played `iterations`
// times: 0..1, the most its wave reaches with the envelope then (its
// offset's size and the magnitude); 0 before it starts and after it ends.
float gamepadEffectStrength(const GamepadEffect &e, uint32_t iterations, uint64_t ms);

} // namespace reluva
