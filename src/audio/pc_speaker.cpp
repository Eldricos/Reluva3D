// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/pc_speaker.h"

#include <algorithm>
#include <cstddef>

namespace reluva::audio {

namespace {

// A square wave sounds louder than its size: this is about a quarter of
// the loudest there is.
constexpr int64_t kLevel = 8000;

// How many of a wave's first `clocks` the speaker is pushed out for: the
// first half of each cycle, and the odd clock.
uint64_t clocksHigh(uint64_t clocks, uint32_t divisor) {
    const uint64_t half = (uint64_t(divisor) + 1) / 2;
    return clocks / divisor * half + std::min(clocks % divisor, half);
}

} // namespace

Sound speakerSound(std::span<const uint16_t> divisors, const SpeakerTiming &timing, int rate) {
    Sound sound;
    sound.rate = rate;
    sound.channels = 1;
    if (rate < 1 || timing.clocksPerStep == 0)
        return sound;
    const uint64_t step = timing.clocksPerStep;
    const uint64_t end = divisors.size() * step;
    sound.samples.resize(size_t(end * uint64_t(rate) / kPcTimerClock));

    // Each sample is the wave's mean over its own time, which keeps high
    // notes from folding back as low ones.
    std::vector<int64_t> pushed(sound.samples.size()); // clocks out less clocks in, in each
    uint64_t began = 0;                                // when the wave playing did
    uint16_t playing = 0;
    const auto sampleAt = [&](uint64_t clock) { return clock * uint64_t(rate) / kPcTimerClock; };
    const auto clockOf = [&](uint64_t sample) {
        return (sample * kPcTimerClock + uint64_t(rate) - 1) / uint64_t(rate);
    };
    for (size_t i = 0; i < divisors.size(); ++i) {
        const uint64_t from = i * step;
        const uint64_t to = from + step;
        if (timing.restarts || divisors[i] != playing)
            began = from;
        playing = divisors[i];
        if (playing == 0)
            continue;
        for (uint64_t at = from; at < to;) {
            const uint64_t sample = sampleAt(at);
            if (sample >= pushed.size())
                break;
            const uint64_t next = std::min(std::max(clockOf(sample + 1), at + 1), to);
            const uint64_t high = clocksHigh(next - began, playing) - clocksHigh(at - began, playing);
            pushed[size_t(sample)] += int64_t(2 * high) - int64_t(next - at);
            at = next;
        }
    }
    for (size_t i = 0; i < pushed.size(); ++i) {
        const auto whole = int64_t(clockOf(i + 1) - clockOf(i));
        sound.samples[i] = int16_t(whole > 0 ? pushed[i] * kLevel / whole : 0);
    }
    return sound;
}

} // namespace reluva::audio
