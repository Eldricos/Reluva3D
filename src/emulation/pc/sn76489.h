// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/port_bus.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::pc {

/**
 * Texas Instruments' SN76489 sound chip, as the PCjr and the Tandy 1000
 * have it at port C0h (docs/common/pc/sn76489.md): three square-wave
 * tones and a noise channel, each with its attenuation, clocked at
 * 3.58 MHz, a quarter of the master clock. Written only.
 */
class Sn76489 : public PortDevice {
public:
    /** Frames a second. */
    static constexpr int kRate = 44100;

    explicit Sn76489(Scheduler &scheduler);
    Sn76489(const Sn76489 &) = delete;
    Sn76489 &operator=(const Sn76489 &) = delete;

    void map(PortBus &bus, uint16_t port = 0xc0);
    /** Appends the sound up to the machine's time, mono at kRate. */
    void produce(std::vector<int16_t> &out);

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** A tone's 10-bit divider, and a channel's attenuation (0 loudest, 15 off), as written. */
    uint16_t divider(int tone) const { return _dividers[size_t(tone)]; }
    uint8_t attenuation(int channel) const { return _attenuation[size_t(channel)]; }

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    void advance();
    void tick();

    Scheduler &_scheduler;
    uint64_t _frames = 0; // made since the machine started
    uint64_t _ticks = 0;  // the chip's ticks, its clock over 16
    std::array<uint16_t, 3> _dividers{};
    std::array<uint16_t, 3> _counts{};
    std::array<bool, 3> _high{};
    std::array<uint8_t, 4> _attenuation{15, 15, 15, 15};
    uint8_t _noise = 0;       // its register: bit 2 white, bits 0-1 the rate
    uint16_t _shift = 0x4000; // the noise's shift register
    uint16_t _noiseCount = 0;
    bool _noiseEdge = false; // its rate's half period, as a tone's
    int _latched = 0;        // the register a data byte goes to: channel times 2, plus 1 for attenuation
    int32_t _lastIn = 0;
    int32_t _lastOut = 0;
    std::vector<int16_t> _made; // since the last produce()
};

} // namespace reluva::pc
