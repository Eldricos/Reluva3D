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
};

/** How many environments EAX names, numbered from 0, the generic one. */
constexpr int kEnvironments = 26;
/** One of them, by its number (0 to kEnvironments - 1). */
const Environment &namedEnvironment(int number);

/**
 * How loud a source `distance` metres off is in what its surroundings
 * reflect, 1 being as it is at `minDistance` or nearer.
 */
double reflectedGain(const Environment &environment, double distance, double minDistance);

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
