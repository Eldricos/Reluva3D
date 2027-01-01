// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/types.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::audio {

/** The PC's timer chip's clock in hertz: a speaker's tone is it over a whole divisor. */
constexpr int kSpeakerClock = 1193182;
/** The lowest tone a step can have (the timer's largest divisor, 65535, is 18.2 Hz) and the highest. */
///@{
constexpr int kSpeakerLowest = 19;
constexpr int kSpeakerHighest = 20000;
///@}
/** The most ticks a step, and a whole sound, can have. */
///@{
constexpr int kSpeakerStepTicks = 1000;
constexpr int kSpeakerMostTicks = 4000;
///@}

/**
 * A stretch of a PC-speaker sound: a square wave going from `from` to `to`
 * hertz over `ticks`, its pitch set afresh at the start of each tick and
 * held through it, as a program setting the timer on each tick of its
 * clock did. `from` 0 is the speaker off for the ticks (`to` 0 too).
 */
struct SpeakerStep {
    int from = 0;
    int to = 0;
    int ticks = 1;

    /** Equal when every field is. */
    bool operator==(const SpeakerStep &) const = default;
};

/** How a speaker sound is made into samples (renderSpeaker). */
struct SpeakerVoicing {
    int tickRate = 140;   // the steps' ticks a second
    int amplitude = 5000; // the square wave's, each side of 0; 0 while the speaker is off
    int lowPassHz = 0;    // a one-pole low-pass's cutoff, softening the edges; 0 for none
};

/** Each tick's tone in hertz, 0 for off, as renderSpeaker plays it: a sweep's by whole hertz, ending at its `to`. */
std::vector<int> speakerTones(const std::vector<SpeakerStep> &steps);

/**
 * A speaker sound as mono samples at `rate`: tick n starts at frame
 * n * rate / tickRate, so a sound is as many frames long at any rate as its
 * ticks come to, rounded down. Each tone is the timer's nearest, the clock
 * over a whole divisor; the wave runs on unbroken from tone to tone, held
 * where it is while the speaker is off (docs/common/audio/speaker.md).
 */
Sound renderSpeaker(const std::vector<SpeakerStep> &steps, int rate, const SpeakerVoicing &voicing = {});

/**
 * Steps written as text, between spaces: `<hz>x<ticks>` a tone held,
 * `<from>-<to>x<ticks>` a sweep, `0x<ticks>` the speaker off, the tones
 * kSpeakerLowest to kSpeakerHighest. @return what's wrong, naming the step, for
 * a step that isn't one or out of its range, more than kSpeakerMostTicks in
 * all, or none.
 */
Error parseSpeakerSteps(std::string_view text, std::vector<SpeakerStep> &out);
/** Steps as parseSpeakerSteps reads them. */
std::string formatSpeakerSteps(const std::vector<SpeakerStep> &steps);

/**
 * The PC speaker's one voice, through a mixer: a sound cuts the one
 * sounding unless that one's priority is higher.
 */
class SpeakerVoice {
public:
    /** @param mixer What it plays through; null plays nothing, and nothing is ever sounding. */
    explicit SpeakerVoice(Mixer *mixer) : _mixer(mixer) {}

    /** @return Whether it's played: not for an empty sound, nor while one of higher priority sounds. */
    bool play(std::shared_ptr<const Sound> sound, int priority, SoundType type = SoundType::kEffects);
    /** Stops what's sounding. */
    void stop();
    /** Whether a sound is still sounding (till the mixer's next mix() after its end). */
    bool sounding() const;
    /** The priority of the sound last played. */
    int priority() const { return _priority; }

private:
    Mixer *_mixer;
    SoundHandle _handle = kNoSound;
    int _priority = 0;
};

} // namespace reluva::audio
