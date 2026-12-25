// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::agi {

/** How many times a second a sound's clock ticks. */
constexpr int kSoundTicksPerSecond = 60;

/** One note of a part. */
struct Note {
    uint16_t duration = 0; ///< In ticks.
    /** A tone: what the sound chip's clock is divided by, 0-1023. Noise: its kind, 0-7. */
    uint16_t pitch = 0;
    uint8_t attenuation = 0; ///< How much softer than the loudest, 0-15; kSilent isn't heard.

    /** A tone's pitch, in Hz; 0 where the chip has none. */
    double frequency() const;
};

/** The attenuation of a note that isn't heard. */
constexpr uint8_t kSilent = 15;

/** The part that is noise; the three before it are tones. */
constexpr size_t kNoisePart = 3;

/** A sound resource: a piece in four parts, played together. */
struct Sound {
    std::array<std::vector<Note>, 4> parts;
    size_t size = 0; ///< Bytes read, to the end of the last part.

    /** The longest part's length, in ticks. */
    uint32_t duration() const;
};

/**
 * Reads a sound resource.
 * @return An error if a part of it is past its end.
 */
Error parseSound(std::span<const uint8_t> resource, Sound &out);

} // namespace reluva::agi
