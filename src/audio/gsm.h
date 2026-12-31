// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reluva::audio {

/**
 * GSM 06.10 full-rate speech, the first digital mobile phones' codec
 * (docs/common/audio/gsm.md): 8000 samples a second, 160 to a frame. How a
 * frame's fields are packed into bits differs between files, so whoever
 * reads the file unpacks them.
 */
class GsmDecoder {
public:
    static constexpr int kFrameSamples = 160;

    /** A quarter of a frame: the pulses a 40-sample stretch is made from. */
    struct Subframe {
        int lag = 0;                  // 7 bits: how far back it repeats the sound before it
        int gain = 0;                 // 2 bits: how strongly
        int grid = 0;                 // 2 bits: the first pulse's place
        int peak = 0;                 // 6 bits: the pulses' size
        std::array<int, 13> pulses{}; // 3 bits each, three samples apart
    };
    struct Frame {
        std::array<int, 8> ratios{}; // the filter's log area ratios: 6, 6, 5, 5, 4, 4, 3 and 3 bits
        std::array<Subframe, 4> subframes;
    };

    /** Decodes the frame after the last; every field in its bits' range. */
    void decode(const Frame &frame, std::span<int16_t, kFrameSamples> out);

private:
    void filter(const std::array<int16_t, 8> &ratios, std::span<int16_t> samples);

    std::array<int16_t, 160> _excitation{}; // the last 120 samples of it, then the subframe's 40
    std::array<int16_t, 8> _lastRatios{};
    std::array<int16_t, 9> _lattice{};
    int _lag = 40;
    int16_t _emphasis = 0;
};

} // namespace reluva::audio
