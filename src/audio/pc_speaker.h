// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A PC's own speaker, as DOS games play it:
// docs/common/audio/pc-speaker.md.

#include "audio/mixer.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>

namespace reluva::audio {

/** What a program has the speaker do: a note, by the two ports it's played through. */
struct SpeakerTone {
    bool isOn = false;    ///< The low two bits of port 0x61, which a program sets and clears together.
    uint16_t divisor = 0; ///< What the timer chip divides its clock by, through port 0x42; 0 is 65,536.

    bool operator==(const SpeakerTone &) const = default;
};

/**
 * The speaker's square wave, for a game that goes by a timer: it says at
 * each step of that what the speaker is given, and the steps are heard one
 * after another, each for as long as it lasts, however unevenly they come.
 * Thread-safe.
 */
class PcSpeaker : public OutputStream {
public:
    static constexpr int kClock = 1193182; ///< The timer chip's, a second.

    explicit PcSpeaker(int stepsPerSecond);

    /** The next step begins. */
    void step(const SpeakerTone &tone);

    void read(int16_t *out, int frames, int rate) override;

private:
    /** In the chip's clocks, with 32 bits below one. */
    using Time = int64_t;

    void startStep();
    void startHalf(bool isHigh);
    Time play(Time time);

    std::mutex _mutex;
    const Time _stepTime;
    std::deque<SpeakerTone> _steps; ///< Those still to be heard.
    size_t _mostSteps;              ///< That wait; past it the oldest are dropped.

    SpeakerTone _tone;  ///< The step's that's heard.
    Time _stepLeft = 0; ///< Of it; 0 once the next is late.
    Time _late = 0;     ///< By how much it is.
    bool _isHigh = false;
    Time _halfLeft = 0; ///< Until the wave goes from high to low, or back.
};

} // namespace reluva::audio
