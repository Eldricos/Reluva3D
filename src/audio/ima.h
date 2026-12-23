// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <algorithm>
#include <cstdint>

namespace reluva::audio {

/** The published IMA/DVI ADPCM standard's quantiser steps, by step index. */
inline constexpr int16_t kImaSteps[89] = {
    7,    8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,   28,
    31,   34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,  118,
    130,  143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,  494,
    544,  598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878, 2066,
    2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
/** How each code, but for its sign, changes the step index. */
inline constexpr int kImaIndexSteps[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

/** One channel of IMA ADPCM as it's decoded: where the last code left it. */
struct ImaChannel {
    int sample = 0;
    int index = 0; ///< Into kImaSteps.

    /** The sample a 4-bit code gives. */
    int16_t decode(unsigned code) {
        const int step = kImaSteps[index];
        int diff = step >> 3;
        if (code & 4)
            diff += step;
        if (code & 2)
            diff += step >> 1;
        if (code & 1)
            diff += step >> 2;
        sample = std::clamp(code & 8 ? sample - diff : sample + diff, -32768, 32767);
        index = std::clamp(index + kImaIndexSteps[code & 7], 0, 88);
        return int16_t(sample);
    }
};

} // namespace reluva::audio
