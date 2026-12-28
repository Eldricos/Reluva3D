// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/pc/sn76489.h"

#include <algorithm>

namespace reluva::pc {

namespace {

// The chip's clock is the master's over 4, and it counts in sixteenths of it.
constexpr uint64_t kCyclesPerTick = 64;
// Each attenuation's level, 2 dB apart *(published)*, a channel at its
// loudest a quarter of full scale *(guessed)*: 4096 x 10^(-step / 10).
constexpr std::array<int32_t, 16> kLevels = {4096, 3254, 2584, 2053, 1631, 1295, 1029, 817,
                                             649,  516,  410,  325,  258,  205,  163,  0};
// The filter that takes out a level held, as the speaker's: the chip's
// output is a level above 0, not a wave about it.
constexpr int32_t kKeep = 65209; // 0.995 in 16 bits

} // namespace

Sn76489::Sn76489(Scheduler &scheduler) : _scheduler(scheduler) {
}

void Sn76489::map(PortBus &bus, uint16_t port) {
    bus.map(port, 1, this);
}

uint8_t Sn76489::in(uint16_t) {
    return 0xff;
}

// A byte with bit 7 set latches a register and gives its low 4 bits:
// bits 5-6 the channel, bit 4 its attenuation; one with bit 7 clear gives
// a tone's high 6 bits (TI's datasheet) *(published)*.
void Sn76489::out(uint16_t, uint8_t value) {
    advance();
    if (value & 0x80)
        _latched = (value >> 5 & 3) * 2 + (value >> 4 & 1);
    const int channel = _latched / 2;
    if (_latched & 1) {
        if (value & 0x80)
            _attenuation[size_t(channel)] = value & 0x0f;
        return;
    }
    if (channel == 3) {
        if (value & 0x80) {
            _noise = value & 0x07;
            _shift = 0x4000; // a write restarts the noise
        }
        return;
    }
    uint16_t &d = _dividers[size_t(channel)];
    d = value & 0x80 ? uint16_t((d & 0x3f0) | (value & 0x0f)) : uint16_t((d & 0x0f) | (value & 0x3f) << 4);
}

// A tone's output turns each `divider` ticks, 0 counting as 1024; 1, far
// past hearing, holds it high, as digitized sound on the chip has it
// *(guessed)*. The noise shifts each 32, 64 or 128 ticks (the clock over
// 512, 1024 or 2048), or at tone 3's rise; white noise's feedback is bits
// 0 and 1 of 15 *(guessed)*, periodic noise's bit 0 alone.
void Sn76489::tick() {
    bool rise3 = false;
    for (size_t t = 0; t < 3; ++t) {
        if (_counts[t] > 1) {
            --_counts[t];
            continue;
        }
        _counts[t] = _dividers[t] ? _dividers[t] : 1024;
        _high[t] = _dividers[t] == 1 || !_high[t];
        rise3 = t == 2 && _high[t];
    }
    bool shift = false;
    if ((_noise & 3) == 3) {
        shift = rise3;
    } else if (_noiseCount > 1) {
        --_noiseCount;
    } else {
        _noiseCount = uint16_t(16u << (_noise & 3));
        _noiseEdge = !_noiseEdge;
        shift = _noiseEdge;
    }
    if (shift) {
        const uint16_t in = (_noise & 4) ? uint16_t((_shift ^ _shift >> 1) & 1) : uint16_t(_shift & 1);
        _shift = uint16_t(_shift >> 1 | in << 14);
    }
}

void Sn76489::advance() {
    const uint64_t due = _scheduler.now() * kRate / kClockRate;
    for (; _frames < due; ++_frames) {
        const uint64_t to = (_frames + 1) * kClockRate / kRate / kCyclesPerTick;
        int64_t sum = 0;
        int n = 0;
        for (; _ticks < to; ++_ticks, ++n) {
            tick();
            int32_t level = 0;
            for (size_t t = 0; t < 3; ++t)
                if (_high[t])
                    level += kLevels[_attenuation[t]];
            if (_shift & 1)
                level += kLevels[_attenuation[3]];
            sum += level;
        }
        const auto in = int32_t(n ? sum / n : 0);
        const int32_t out = in - _lastIn + int32_t(int64_t(_lastOut) * kKeep / 65536);
        _lastIn = in;
        _lastOut = out;
        _made.push_back(int16_t(std::clamp(out, -32768, 32767)));
    }
}

void Sn76489::produce(std::vector<int16_t> &out) {
    advance();
    out.insert(out.end(), _made.begin(), _made.end());
    _made.clear();
}

void Sn76489::sync(SavedState &s) {
    s.part("sn76489");
    s.io(_frames);
    s.io(_ticks);
    s.io(_dividers);
    s.io(_counts);
    s.io(_high);
    s.io(_attenuation);
    s.io(_noise);
    s.io(_shift);
    s.io(_noiseCount);
    s.io(_noiseEdge);
    s.io(_latched);
    _latched &= 7; // a channel's register, as a latch byte sets it
    s.io(_lastIn);
    s.io(_lastOut);
    s.io(_made);
}

} // namespace reluva::pc
