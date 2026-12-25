// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "audio/stream.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::audio {

// The PC's own speaker, which is only ever pushed out or let back
// (docs/common/audio/pc-speaker.md): by the timer chip for a tone, or by
// the program, a bit at a time, for a sampled sound.

/** The timer chip's clock, and how often it interrupts the program unless told otherwise, in Hz. */
///@{
constexpr double kPcTimerRate = 1193182;
constexpr double kPcTickRate = kPcTimerRate / 65536;
///@}

/** A tone: the timer's divisor (kPcTimerRate / its pitch; 0 for silence), and how many ticks it lasts. */
struct SpeakerNote {
    uint16_t divisor = 0;
    uint16_t ticks = 0;
    /** Equal when both are. */
    bool operator==(const SpeakerNote &) const = default;
};

/** What the speaker's cone does with the voltage on it: follows its changes, but settles back from what stays. */
class SpeakerCone {
public:
    /** At `rate` samples a second. */
    explicit SpeakerCone(int rate);
    /** The next sample, for how much of its time the speaker was pushed out (0 to 1). */
    int16_t move(double pushed);

private:
    double _settle;
    double _rest = 0;
};

/**
 * The speaker as a program drives it while it runs: the two bits of port
 * 0x61 it hangs on, and the timer chip's counter for it.
 */
class PcSpeaker {
public:
    /** At `rate` samples a second, left alone at first. */
    explicit PcSpeaker(int rate);

    /** Whether the counter runs, and whether what it puts out reaches the speaker. When it stands, that's high. */
    void setPort(bool counts, bool heard);
    /** Whether either is so. */
    bool on() const { return _counts || _heard; }
    /** What the counter counts from (kPcTimerRate / the tone's pitch). It starts over. */
    void setDivisor(uint16_t divisor);

    /** Lets that much time pass, in the timer's clocks, and adds the samples it makes to `out`. */
    void pass(double clocks, std::vector<int16_t> &out);
    /** The same, with the speaker held out or let back whatever the port says. */
    void hold(bool pushed, double clocks, std::vector<int16_t> &out);

private:
    template<typename Pushed>
    void make(double clocks, std::vector<int16_t> &out, Pushed pushed);

    SpeakerCone _cone;
    double _step;       // clocks a sample lasts,
    double _left;       // how many the present one still does,
    double _pushed = 0; // and for how many the speaker has been out in it
    bool _counts = false;
    bool _heard = false;
    double _divisor = 65536;
    double _count = 0; // clocks since a period of the tone's began
};

/** A tune on the speaker, a note at a time. */
class SpeakerTune : public Stream {
public:
    /** Plays it `loops` times (0: until stopped), at `rate` samples a second. */
    SpeakerTune(std::vector<SpeakerNote> notes, int rate, int loops = 1);

    int read(int16_t *out, int samples) override;
    bool stereo() const override { return false; }
    int rate() const override { return _rate; }
    bool ended() const override { return _note >= _notes.size(); }

private:
    void next();

    std::vector<SpeakerNote> _notes;
    SpeakerCone _cone;
    int _rate;
    int _loops;
    size_t _note = 0;
    double _time = 0; // in the timer's clocks since the note began
};

/** A sound sampled in single bits, the highest of each byte first, `bitsPerSecond` of them. */
Sound speakerSample(std::span<const uint8_t> bits, double bitsPerSecond, int rate);

} // namespace reluva::audio
