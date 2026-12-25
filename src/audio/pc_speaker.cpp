// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/pc_speaker.h"

#include "audio/wav.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace reluva::audio {

namespace {

// A quarter of the full scale: a square wave sounds louder than its height.
constexpr int64_t kLevel = 8192;

/** For how many of a note's first `clocks` the wave is high: it is for the longer half of each cycle, the first. */
int64_t highClocks(int64_t clocks, int64_t divisor) {
    const int64_t high = divisor - divisor / 2;
    return clocks / divisor * high + std::min(clocks % divisor, high);
}

} // namespace

Sound renderSpeaker(std::span<const SpeakerNote> notes, int rate) {
    Sound out;
    out.rate = rate;
    out.channels = 1;
    out.format = kWavePCM;
    int64_t total = 0;
    for (const SpeakerNote &note : notes)
        total += note.clocks;
    out.samples.reserve(size_t(total * rate / kPcTimerClock) + 1);
    int64_t start = 0; // of the note, in clocks
    int64_t at = 0;    // what is rendered so far
    int64_t sum = 0;   // the unfinished sample's clocks high, less those low
    for (const SpeakerNote &note : notes) {
        const int64_t end = start + note.clocks;
        while (at < end) {
            const int64_t sampleStart = int64_t(out.samples.size()) * kPcTimerClock / rate;
            const int64_t sampleEnd = int64_t(out.samples.size() + 1) * kPcTimerClock / rate;
            const int64_t to = std::min(end, sampleEnd);
            if (note.divisor > 0)
                sum += 2 * (highClocks(to - start, note.divisor) - highClocks(at - start, note.divisor)) - (to - at);
            at = to;
            if (at == sampleEnd) {
                out.samples.push_back(int16_t(sum * kLevel / (sampleEnd - sampleStart)));
                sum = 0;
            }
        }
        start = end;
    }
    return out;
}

} // namespace reluva::audio
