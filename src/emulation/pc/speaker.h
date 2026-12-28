// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/pit.h"

#include <cstdint>
#include <vector>

namespace reluva::pc {

/**
 * The PC's speaker (docs/common/pc/speaker.md): driven by counter 2's
 * output and port 61h's bit 1, as the timer gives them, as sound. Each
 * frame is the share of its time the input was high, so a tone above
 * half the rate comes out as its average, and the wave a program makes
 * by writing port 61h itself is heard as a level.
 */
class Speaker {
public:
    /** Frames a second. */
    static constexpr int kRate = 44100;

    /** On `pit`'s changes to the speaker's input; both must outlive it. */
    Speaker(Scheduler &scheduler, Pit &pit);
    Speaker(const Speaker &) = delete;
    Speaker &operator=(const Speaker &) = delete;
    ~Speaker();

    /** Appends the sound up to the machine's time, mono at kRate. */
    void produce(std::vector<int16_t> &out);

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    void advance();

    Scheduler &_scheduler;
    Pit &_pit;
    uint64_t _frames = 0; // made since the machine started
    int32_t _lastIn = 0;  // the filter's input and output a frame ago
    int32_t _lastOut = 0;
    std::vector<int16_t> _made; // since the last produce()
};

} // namespace reluva::pc
