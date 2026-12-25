// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"

#include <cstdint>
#include <span>

namespace reluva::audio {

/** The PC timer chip's clock in Hz. Channel 2 of it, divided, sounds the speaker. */
constexpr int kPcTimerClock = 1193182;

/** One note of the PC speaker (docs/common/audio/pc-speaker.md). */
struct SpeakerNote {
    int divisor = 0; // of kPcTimerClock, for its pitch; 0 for silence
    int clocks = 0;  // how long it lasts, in the same clock

    bool operator==(const SpeakerNote &) const = default;
};

/**
 * The notes one after another as mono samples: square waves, each sample
 * the wave's mean over its time, so that high notes don't whistle.
 */
Sound renderSpeaker(std::span<const SpeakerNote> notes, int rate = 44100);

} // namespace reluva::audio
