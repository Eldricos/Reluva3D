// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A PC's own speaker, driven by its timer. See docs/common/audio/pc-speaker.md.

#include "audio/sound.h"

#include <cstdint>
#include <span>

namespace reluva::audio {

/** The PC timer's clock, in Hz: what it divides for each of its counters. */
constexpr uint32_t kPcTimerClock = 1193182;

/** How a program plays its notes. */
struct SpeakerTiming {
    /** How long each lasts, in the timer's clocks (what the program divides it by for its interrupt). */
    uint32_t clocksPerStep = 65536;
    /**
     * Whether the timer is told each note, even the same again: its wave
     * then starts over at every step. Otherwise only when it changes.
     */
    bool restarts = true;
};

/**
 * A sound made of notes one after another, each the number the speaker's
 * wave is made by dividing the timer's clock by, or 0 for silence.
 * @param rate Samples a second of the result, which is mono.
 */
Sound speakerSound(std::span<const uint16_t> divisors, const SpeakerTiming &timing, int rate = 44100);

} // namespace reluva::audio
