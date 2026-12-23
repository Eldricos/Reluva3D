// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::audio {

/**
 * The place a listener is in, by how it reverberates, in the terms of
 * Creative's Environmental Audio Extensions 2.0
 * (docs/common/audio/environments.md). Levels are in hundredths of a
 * decibel, -10000 (none) upwards; "high" is at 5000 Hz.
 */
struct Environment {
    /** Everything reflected: its level, and how much less at high frequencies. */
    ///@{
    int32_t room = -10000;
    int32_t roomHigh = 0;
    ///@}
    /** Seconds for the reverberation to fall 60 dB, and the high's as a ratio of it. */
    ///@{
    float decayTime = 1.49f;
    float decayHighRatio = 0.83f;
    ///@}
    /** The first reflections: their level, and seconds after the direct sound. */
    ///@{
    int32_t reflections = -2602;
    float reflectionsDelay = 0.007f;
    ///@}
    /** The reverberation: its level, and seconds after the first reflection. */
    ///@{
    int32_t reverb = 200;
    float reverbDelay = 0.011f;
    ///@}
    /** 0 (distinct echoes) to 1 (as dense as can be). */
    float diffusion = 1;
    /** What air takes from high frequencies, a metre. */
    float airAbsorptionHigh = -5;
    /** Whether the air limits how long high frequencies may last. */
    bool limitHighDecay = true;
    /** As a source's rolloff factor, for what's reflected; 0 leaves it to the place. */
    float roomRolloff = 0;
    /** How big it is, in metres; `resized` changes it and what follows from it. */
    float size = 7.5f;
};

/** How many environments EAX names, numbered from 0, the generic one. */
constexpr int kEnvironments = 26;
/** One of them, by its number (0 to kEnvironments - 1). */
const Environment &namedEnvironment(int number);

/** Which of an environment's properties change with its size. */
struct SizeScales {
    bool decayTime = true;
    bool reflections = true; // only while their delay does too
    bool reflectionsDelay = true;
    bool reverb = true;
    bool reverbDelay = true;
};
/** The environment made `metres` big (1 to 100), its walls as they were. */
Environment resized(const Environment &environment, float metres, const SizeScales &scales = {});

/** An environment as EAX 1.0 describes one. */
struct SimpleEnvironment {
    int number = 0;           // which of the named ones it starts from
    float volume = 0.5f;      // 0 to 1, a linear level
    float decayTime = 1.493f; // seconds
    float damping = 0.5f;     // the high decay time, as a ratio of it
};
/** One of the named environments, as EAX 1.0 has it. */
const SimpleEnvironment &simpleEnvironment(int number);
/** What it comes to in EAX 2.0's terms. */
Environment environmentOf(const SimpleEnvironment &simple);

/**
 * What a source's own way to the listener does to it, in EAX 2.0's terms.
 * Levels are in hundredths of a decibel, 0 taking nothing away; "high" ones
 * are what high frequencies lose besides.
 */
struct EnvironmentSource {
    /** Corrections to the direct sound and to what's reflected of it. */
    ///@{
    int32_t direct = 0;
    int32_t directHigh = 0;
    int32_t room = 0;
    int32_t roomHigh = 0;
    ///@}
    /** Something in the way, in the same place: it muffles the direct sound. */
    ///@{
    int32_t obstruction = 0;
    float obstructionLowRatio = 0; // how much of it low frequencies lose
    ///@}
    /** A wall between two places: it muffles what's reflected too. */
    ///@{
    int32_t occlusion = 0;
    float occlusionLowRatio = 0.25f;
    float occlusionRoomRatio = 0.5f; // how much of it the reflected loses again
    ///@}
    /** Added to the environment's. */
    float roomRolloff = 0;
    /** Times the environment's. */
    float airAbsorption = 1;
    /** What high frequencies lose behind a directed source. */
    int32_t outsideHigh = 0;
    /** Whether its direction and distance are followed: see EAX's flags. */
    ///@{
    bool directHighAuto = true;
    bool roomAuto = true;
    bool roomHighAuto = true;
    ///@}
};

/** Where a source is, and what 3D sound has made of its direct level. */
struct SourcePlace {
    double distance = 0; // metres, as is the next
    double minDistance = 1;
    double rolloff = 1;     // the direct sound's own rolloff factor
    double attenuation = 1; // the direct sound's gain, by distance and cone
    double outside = 0;     // of the cone: 0 inside, 1 behind the source
    /** The cone: whole angles in degrees, and the level behind. */
    ///@{
    double insideCone = 360;
    double outsideCone = 360;
    int32_t outsideVolume = 0;
    ///@}
};

/**
 * What a source sends, as gains: straight to the listener (on top of the
 * place's attenuation) and to the EnvironmentReverb, each with its ratio
 * of high to low frequencies (0 to 1).
 */
struct EnvironmentSends {
    double direct = 1;
    double directHigh = 1;
    double room = 1;
    double roomHigh = 1;
};
/** A source's sends; without a `place`, for one that isn't in 3D. */
EnvironmentSends sendsOf(const Environment &environment, const EnvironmentSource &source, const SourcePlace *place);

/**
 * The pole p of a low-pass, y += (1 - p) * (x - y), that passes `ratio` as
 * much at 5000 Hz as at 0 Hz, at `rate` frames a second. Over 1 it lifts
 * what's high instead, p negative.
 */
double highPole(double ratio, int rate);

/**
 * Makes an Environment's reflections and reverberation of the sounds in
 * it: one sum of them in, two speakers out.
 */
class EnvironmentReverb {
public:
    /**
     * The environment, at `rate` frames a second. What's sounding goes on
     * in it, unless the rate has changed.
     */
    void set(const Environment &environment, int rate);
    /** Adds what `frames` of `in` give to `out`, interleaved stereo. */
    void add(const double *in, double *out, size_t frames);

private:
    static constexpr size_t kTaps = 4;
    static constexpr size_t kLines = 8;
    static constexpr size_t kDiffusers = 2;

    /** A one-pole low-pass, with a gain of its own. */
    struct Damping {
        double gain = 1;
        double pole = 0;
        double last = 0;
        double run(double x) { return last = gain * (1 - pole) * x + pole * last; }
    };
    /** Sound going round: `at` is the oldest frame, the next written over. */
    struct Line {
        std::vector<double> frames;
        size_t at = 0;
        Damping damping;
    };

    void resize();

    int _rate = 0;
    std::vector<double> _past; // what came in, the last half second
    size_t _pastAt = 0;
    Damping _roomDamping;
    std::array<std::array<size_t, kTaps>, 2> _taps{}; // each speaker's, frames back
    double _reflectionsGain = 0;
    size_t _reverbFrom = 0;
    double _reverbGain = 0;
    double _diffusion = 0;
    std::array<Line, kDiffusers> _diffusers;
    std::array<Line, kLines> _lines;
};

} // namespace reluva::audio
