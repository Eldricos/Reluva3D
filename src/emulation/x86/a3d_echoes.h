// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::x86 {

/**
 * Takes a share of a sound's high frequencies off, as A3D's equalisation
 * and materials do: 1 leaves them, 0 leaves none.
 */
class A3dTone {
public:
    /** For sound at `rate` samples a second. */
    explicit A3dTone(int rate);
    double pass(double sample, double high);

private:
    double _follow;
    double _low = 0;
};

/**
 * What's heard of a source by reflection: its own sound again, later,
 * quieter, duller and from elsewhere for each surface it comes off. A
 * reflection keeps its tag from one audio frame to the next, by which its
 * changes are heard as a glide and not as clicks.
 */
class A3dEchoes {
public:
    struct Echo {
        uint32_t tag = 0;
        double gain = 0;  // 0 to 1
        double high = 1;  // the share of its high frequencies left
        double delay = 0; // seconds after the sound itself
        double side = 0;  // -1 left to 1 right
    };
    /** The longest delay there can be, in seconds. */
    static constexpr double kLongest = 2;

    explicit A3dEchoes(int rate);
    /** The reflections from here on. */
    void set(const std::vector<Echo> &echoes);
    /** The reflections (stereo) heard during `count` frames of the sound. */
    std::vector<int16_t> pass(const int16_t *samples, size_t count, int channels);
    /** How many frames after the sound's end the last of them does. */
    size_t tail() const;

private:
    struct Voice {
        Echo now;
        Echo wanted;
        A3dTone tone;
    };
    int _rate;
    std::vector<Voice> _voices;
    std::vector<float> _kept; // the sound's last kLongest seconds, round and round
    size_t _next = 0;
    bool _started = false;
};

} // namespace reluva::x86
