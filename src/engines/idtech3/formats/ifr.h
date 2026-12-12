// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::idtech3 {

/**
 * An Immersion Studio project (`.ifr`): named force feedback effects, which
 * Jedi Outcast's single player plays from 1.03 (`fffx/`). Each effect is
 * one or more periodic forces started together. See
 * docs/engines/idtech3/formats/ifr.md.
 */
struct IfrFile {
    /// A wave pushed along a direction for a while, as DirectInput describes
    /// one: levels 0 to 10000, times in microseconds.
    struct Periodic {
        enum class Wave : uint8_t { kSine, kSquare, kTriangle, kSawtoothUp, kSawtoothDown };
        Wave wave = Wave::kSine;
        int32_t magnitude = 5000;
        int32_t offset = 0; // -10000..10000, added to the wave
        int32_t phase = 0;  // hundredths of a degree into the wave it starts at
        int32_t period = 1000000;
        int32_t duration = -1; // -1: until stopped
        int32_t startDelay = 0;
        // Hundredths of a degree clockwise from north, the side the force
        // comes from (DirectInput's polar direction): 9000 east, along +X.
        int32_t direction = 0;
        int32_t gain = 10000;
        int32_t iterations = 1;
        // The envelope: from attackLevel to the magnitude over attackTime,
        // and to fadeLevel over the last fadeTime (not when it's endless).
        int32_t attackLevel = 0;
        int32_t attackTime = 0;
        int32_t fadeLevel = 0;
        int32_t fadeTime = 0;
    };
    struct Effect {
        std::string name;
        std::vector<Periodic> parts;
    };
    std::vector<Effect> effects; // in the file's order

    // By name, as Immersion Studio wrote it ("saberon"); nullptr if none.
    const Effect *find(std::string_view name) const;
};

// False if the data isn't an Immersion Studio project.
bool parseIfr(const std::vector<uint8_t> &data, IfrFile &out);

} // namespace reluva::idtech3
