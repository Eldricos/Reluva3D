// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The ports, timers and status are from Yamaha's published YM3812
// application manual and YMF262 data sheet; docs/common/audio/opl.md says
// which fact is from which, and what was inferred.

#include "audio/opl_chip.h"

#include <opl3.h>

namespace reluva::audio {

namespace {

constexpr uint8_t kFlag1 = 0x40;
constexpr uint8_t kFlag2 = 0x20;
// Write-ups agree only that an OPL2's status ANDed with 06h isn't 0, which
// is how programs tell it from an OPL3.
constexpr uint8_t kOPL2StatusBits = 0x06;
constexpr uint8_t kWaveSelect = 0x20;
constexpr int kSecondBank = 0x100;
constexpr int kFirstWave = 0xe0;
// Samples a timer's count goes up by one in: 80 µs and 320 µs at the 3.6 MHz
// the YM3812 manual gives them for.
constexpr uint64_t kTimer1Samples = 4;
constexpr uint64_t kTimer2Samples = 16;
// About a sixth of a second: more than any mixer asks for at once. Past it,
// what was made first is dropped, so a machine run faster than the sound is
// heard doesn't lag behind it.
constexpr size_t kMostQueued = 8192;

} // namespace

struct OPLChip::Chip {
    opl3_chip opl;
};

OPLChip::OPLChip(Kind kind) : _kind(kind), _chip(std::make_unique<Chip>()) {
    reset();
}

OPLChip::~OPLChip() = default;

void OPLChip::reset() {
    // Nuked's rate is for its own resampler, which isn't used.
    OPL3_Reset(&_chip->opl, uint32_t(kClockRate / kCyclesPerSample));
    _index = 0;
    _opl3Mode = false;
    _waveSelect = false;
    _waves.fill(0);
    _timer1 = {};
    _timer2 = {};
    _status = 0;
    _cycles = 0;
    _clockSamples = 0;
    _madeSamples = 0;
    _queue.clear();
    _previous = {};
    _next = {};
    _phase = 0;
}

void OPLChip::write(int port, uint8_t value) {
    if (port < 0 || port > (_kind == kOPL3 ? 3 : 1))
        return;
    // A0 tells an index from data; A1 picks the bank for an index, and data
    // goes to the last index whichever A1 it comes with (YMF262 data sheet).
    if ((port & 1) == 0)
        _index = (port & 2 ? kSecondBank : 0) | value;
    else
        writeRegister(_index, value);
}

uint8_t OPLChip::read(int port) const {
    if (port != 0)
        return 0xff;
    return _kind == kOPL2 ? uint8_t(_status | kOPL2StatusBits) : _status;
}

void OPLChip::writeRegister(int reg, uint8_t value) {
    switch (reg) {
    case 0x02:
        _timer1.preset = value;
        return;
    case 0x03:
        _timer2.preset = value;
        return;
    case 0x04:
        writeTimerControl(value);
        return;
    case 0x105:
        _opl3Mode = value & 1;
        break;
    default:
        break;
    }
    // The second bank takes data only once NEW is set (YMF262 data sheet).
    if (reg >= kSecondBank && reg != 0x105 && !_opl3Mode)
        return;
    if (_kind == kOPL2) {
        if (reg == 0x01) {
            const bool on = value & kWaveSelect;
            if (on != _waveSelect) {
                _waveSelect = on;
                for (int i = 0; i < int(_waves.size()); ++i)
                    writeWave(kFirstWave + i, _waves[size_t(i)]);
            }
            return;
        }
        if (reg >= kFirstWave) {
            _waves[size_t(reg - kFirstWave)] = value;
            writeWave(reg, value);
            return;
        }
    }
    // Buffered: writes made at the same moment of the machine's time
    // reach the sound two samples apart, so a key let go of and pressed
    // again is still heard.
    OPL3_WriteRegBuffered(&_chip->opl, uint16_t(reg), value);
}

void OPLChip::writeWave(int reg, uint8_t value) {
    // An OPL2's operators all play sines until WSE is set. Nuked keeps the
    // waves to the first four while NEW is clear, as the OPL2 has.
    OPL3_WriteRegBuffered(&_chip->opl, uint16_t(reg), _waveSelect ? value : 0);
}

void OPLChip::writeTimerControl(uint8_t value) {
    // With the IRQ reset bit, the other bits are ignored (YM3812 manual).
    if (value & kIRQ) {
        _status = 0;
        return;
    }
    _timer1.masked = value & kFlag1;
    _timer2.masked = value & kFlag2;
    const auto start = [](Timer &timer, bool on) {
        if (on && !timer.running)
            timer.count = timer.preset;
        timer.running = on;
    };
    start(_timer1, value & 0x01);
    start(_timer2, value & 0x02);
}

void OPLChip::tick(Timer &timer, uint8_t flag) {
    if (!timer.running)
        return;
    if (++timer.count != 0)
        return;
    timer.count = timer.preset;
    if (!timer.masked)
        _status |= flag | kIRQ;
}

void OPLChip::advance(uint64_t cycles) {
    _cycles += cycles;
    const uint64_t samples = _cycles / kCyclesPerSample;
    while (_clockSamples < samples) {
        ++_clockSamples;
        // The timers count on the chip's own sample clock, from reset, not
        // from when they were started (inferred).
        if (_clockSamples % kTimer1Samples == 0)
            tick(_timer1, kFlag1);
        if (_clockSamples % kTimer2Samples == 0)
            tick(_timer2, kFlag2);
        if (_madeSamples < _clockSamples)
            makeSample();
    }
}

void OPLChip::makeSample() {
    std::array<int16_t, 2> sample{};
    OPL3_Generate(&_chip->opl, sample.data());
    _queue.push_back(sample);
    if (_queue.size() > kMostQueued)
        _queue.pop_front();
    ++_madeSamples;
}

std::array<int16_t, 2> OPLChip::nextSample() {
    if (_queue.empty())
        makeSample();
    const std::array<int16_t, 2> sample = _queue.front();
    _queue.pop_front();
    return sample;
}

void OPLChip::render(int16_t *out, size_t frames, int rate) {
    if (rate <= 0)
        return;
    if (_rate != 0 && rate != _rate)
        _phase = _phase * uint64_t(rate) / uint64_t(_rate);
    _rate = rate;
    // In whole numbers throughout, so every system makes the same samples.
    const uint64_t step = kCyclesPerSample * uint64_t(rate);
    for (size_t i = 0; i < frames; ++i) {
        for (size_t side = 0; side < 2; ++side) {
            const int64_t a = _previous[side];
            const int64_t b = _next[side];
            out[2 * i + side] = int16_t(a + (b - a) * int64_t(_phase) / int64_t(step));
        }
        _phase += kClockRate;
        while (_phase >= step) {
            _phase -= step;
            _previous = _next;
            _next = nextSample();
        }
    }
}

} // namespace reluva::audio
