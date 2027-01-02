// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A sound placed in 3D for headphones, from Brown and Duda's spherical-head
// model ("A Structural Model for Binaural Sound Synthesis", IEEE
// Transactions on Speech and Audio Processing 6(5), 1998), not from a set of
// measured responses: each ear hears the sound later the farther round the
// head it must go (Woodworth's formula, their equation 2), and duller
// (their one-pole, one-zero head-shadow filter, equations 3 to 5).

#include <vector>

namespace reluva::audio {

/** The head's radius, in metres: the paper's average adult head. */
constexpr double kHeadRadius = 0.0875;

/**
 * What the head does to the sound on its way to one ear, for a source
 * `theta` radians (0 to pi) from that ear's axis: `delay`, in seconds, the
 * time it's later than at the head's centre would be plus the radius over
 * the speed of sound (so none is below 0), and `alpha`, the head-shadow
 * filter's zero (2, a 6 dB lift at high frequencies, facing the ear; 0.1
 * at 150 degrees, the most shadowed).
 */
struct EarPath {
    double delay = 0;
    double alpha = 1;
};
EarPath earPath(double theta);

/**
 * One mono sound to two ears, as the head would bring it, at a sample rate.
 * Place it as it moves; the ears' delays follow there smoothly, so that a
 * moving sound doesn't click.
 */
class Binaural {
public:
    explicit Binaural(int rate);

    /**
     * Where the sound is: `side`, -1 straight to the left to 1 straight to
     * the right, the sine of its angle off ahead (the head model is the same
     * ahead and behind).
     */
    void place(double side);
    /** One sample to each ear. */
    void run(double in, double &left, double &right);
    /** Forgets what it's heard; the ears' delays are at once where it's placed. */
    void reset();

private:
    struct Ear {
        double delay = 0;  // in samples, now
        double target = 0; // and where it's going
        double b0 = 1;
        double b1 = 0;
        double x1 = 0;
        double y1 = 0;
        void aim(const EarPath &path, int rate, double k);
    };
    int _rate;
    double _k; // the bilinear transform's 2 fs over the pole's 2 w0
    double _a1;
    std::vector<double> _line; // the input, as a ring
    size_t _at = 0;
    Ear _left;
    Ear _right;
};

} // namespace reluva::audio
