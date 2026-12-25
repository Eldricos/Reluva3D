// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace reluva::audio {

/**
 * The PC's own speaker, played as most DOS games do: one note at a time, a
 * square wave from the PC's timer (docs/common/audio/pc-speaker.md). Give
 * it to the mixer once (Mixer::playOutput); it's silent between tunes.
 * Thread-safe.
 */
class PCSpeaker : public OutputStream {
public:
    /** The timer's clock, in counts a second. */
    static constexpr uint32_t kClock = 1193182;

    /** A note, both of its numbers in the timer's counts. */
    struct Note {
        uint16_t divisor = 0; // counts in one wave, as a program gives the timer; 0 is silence
        uint32_t length = 0;
    };

    /** Plays the notes in turn, once or until told otherwise, in place of any others. */
    void play(std::vector<Note> notes, bool repeat = false);
    /** Ends what's playing. */
    void stop();
    /** Whether there are notes left to play. */
    bool playing() const;

    void read(int16_t *out, int frames, int rate) override;

private:
    void startNote();

    mutable std::mutex _mutex;
    std::vector<Note> _notes;
    size_t _next = 0; // the note after the one playing
    bool _repeat = false;
    bool _playing = false;
    // What's left of the note and of the wave's half, in counts times _rate,
    // so that a sample is a whole number of them (kClock).
    int _rate = 1;
    int64_t _noteLeft = 0;
    int64_t _halfLeft = 0;
    uint16_t _divisor = 0;
    bool _high = false;
};

} // namespace reluva::audio
