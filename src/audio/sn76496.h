// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::audio {

/**
 * Texas Instruments' SN76496, the sound chip of the IBM PCjr and the Tandy
 * 1000: three square waves and a noise, each with its own volume
 * (docs/common/audio/sn76496.md). Silent until it's written to.
 */
class SN76496 {
public:
    /** Its clock in those computers, in hertz. */
    static constexpr uint32_t kClock = 3579545;

    /** A byte sent to its port. */
    void write(uint8_t value);
    /** Its sound from here on: `frames` mono samples at `rate` a second. */
    void render(int16_t *out, int frames, int rate);

private:
    static constexpr size_t kTones = 3;

    /** A counter that turns its output over each time it runs out. */
    struct Counter {
        uint32_t left = 1;
        bool high = false;
        /** One count; whether its output rose. */
        bool step(uint32_t period);
    };

    void setData(uint8_t low, bool first);
    void step();

    std::array<uint16_t, kTones> _periods{}; // 10 bits
    std::array<uint8_t, kTones + 1> _attenuations{15, 15, 15, 15};
    uint8_t _noise = 0; // its register: the rate, and 4 for white noise
    uint8_t _chosen = 0;
    std::array<Counter, kTones> _tones;
    Counter _noiseCounter;
    uint16_t _shift = 0; // the noise's shift register, of 15 bits
    int32_t _level = 0;  // what it puts out until the next step
    uint64_t _left = 0;  // of the step, in clocks times the rate
};

} // namespace reluva::audio
