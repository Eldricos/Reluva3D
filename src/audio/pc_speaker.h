// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva::audio {

/**
 * The PC's speaker with the PC's timer playing it: one square wave, on or
 * off, of a single loudness (docs/common/audio/pc-speaker.md). Off at first.
 */
class PcSpeaker {
public:
    /** The timer's clock, in hertz: a wave lasts as many of its ticks as it's told. */
    static constexpr uint32_t kClock = 1193182;

    /** Starts a wave of `divisor` ticks from its beginning; 0 is the timer's 65536, and 1, which it doesn't allow, is silent. */
    void play(uint16_t divisor);
    /** Turns it off. */
    void stop() { _on = false; }
    /** Its sound from here on: `frames` mono samples at `rate` a second. */
    void render(int16_t *out, int frames, int rate);

private:
    uint32_t _divisor = 0;
    bool _on = false;
    bool _high = false;
    uint64_t _left = 0; // of the half wave, in ticks times the rate
};

} // namespace reluva::audio
