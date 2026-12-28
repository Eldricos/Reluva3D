// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The ports, timers and status are from Yamaha's published YM3812
// application manual and YMF262 data sheet; docs/common/audio/opl.md says
// which fact is from which, and what was inferred.

#include "audio/opl_chip.h"

#include <opl3.h>

#include <cstddef>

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

namespace {

// A pointer into the chip as an offset from its start, -1 for none; on
// loading, one outside it, or not on a T's boundary, fails.
template<typename T>
void inside(SavedState &s, T *&p, opl3_chip &chip) {
    auto *base = reinterpret_cast<uint8_t *>(&chip);
    int64_t offset = p ? int64_t(reinterpret_cast<uint8_t *>(p) - base) : -1;
    s.io(offset);
    if (!s.isLoading())
        return;
    if (offset == -1) {
        p = nullptr;
    } else if (offset < 0 || uint64_t(offset) + sizeof(T) > sizeof(opl3_chip) || offset % int64_t(alignof(T))) {
        s.fail("an FM chip's pointer outside it");
        p = nullptr;
    } else {
        p = reinterpret_cast<T *>(base + offset);
    }
}

// One of the chip's slots or channels as its index, -1 for none.
template<typename T, size_t N>
void element(SavedState &s, T *&p, T (&all)[N]) {
    int32_t i = p ? int32_t(p - all) : -1;
    s.io(i);
    if (!s.isLoading())
        return;
    if (i < -1 || i >= int32_t(N)) {
        s.fail("an FM chip's slot or channel that isn't");
        i = -1;
    }
    p = i < 0 ? nullptr : &all[i];
}

void syncSlot(SavedState &s, opl3_slot &slot, opl3_chip &chip) {
    element(s, slot.channel, chip.channel);
    if (s.isLoading())
        slot.chip = &chip;
    s.io(slot.out);
    s.io(slot.fbmod);
    inside(s, slot.mod, chip);
    s.io(slot.prout);
    s.io(slot.eg_rout);
    s.io(slot.eg_out);
    s.io(slot.eg_inc);
    s.io(slot.eg_gen);
    s.io(slot.eg_rate);
    s.io(slot.eg_ksl);
    inside(s, slot.trem, chip);
    s.io(slot.reg_vib);
    s.io(slot.reg_type);
    s.io(slot.reg_ksr);
    s.io(slot.reg_mult);
    s.io(slot.reg_ksl);
    s.io(slot.reg_tl);
    s.io(slot.reg_ar);
    s.io(slot.reg_dr);
    s.io(slot.reg_sl);
    s.io(slot.reg_rr);
    s.io(slot.reg_wf);
    s.io(slot.key);
    s.io(slot.pg_reset);
    s.io(slot.pg_phase);
    s.io(slot.pg_phase_out);
    s.io(slot.slot_num);
}

void syncChannel(SavedState &s, opl3_channel &c, opl3_chip &chip) {
    for (opl3_slot *&slot : c.slotz)
        element(s, slot, chip.slot);
    element(s, c.pair, chip.channel);
    if (s.isLoading())
        c.chip = &chip;
    for (int16_t *&out : c.out)
        inside(s, out, chip);
    s.io(c.chtype);
    s.io(c.f_num);
    s.io(c.f_num_reg);
    s.io(c.block);
    s.io(c.block_reg);
    s.io(c.fb);
    s.io(c.con);
    s.io(c.alg);
    s.io(c.ksv);
    s.io(c.cha);
    s.io(c.chb);
    s.io(c.chc);
    s.io(c.chd);
    s.io(c.ch_num);
}

void syncNuked(SavedState &s, opl3_chip &chip) {
    for (opl3_channel &c : chip.channel)
        syncChannel(s, c, chip);
    for (opl3_slot &slot : chip.slot)
        syncSlot(s, slot, chip);
    s.io(chip.timer);
    s.io(chip.eg_timer);
    s.io(chip.eg_timerrem);
    s.io(chip.eg_state);
    s.io(chip.eg_add);
    s.io(chip.eg_timer_lo);
    s.io(chip.newm);
    s.io(chip.nts);
    s.io(chip.rhy);
    s.io(chip.vibpos);
    s.io(chip.vibshift);
    s.io(chip.tremolo);
    s.io(chip.tremolopos);
    s.io(chip.tremoloshift);
    s.io(chip.noise);
    s.io(chip.zeromod);
    for (int32_t &m : chip.mixbuff)
        s.io(m);
    s.io(chip.rm_hh_bit2);
    s.io(chip.rm_hh_bit3);
    s.io(chip.rm_hh_bit7);
    s.io(chip.rm_hh_bit8);
    s.io(chip.rm_tc_bit3);
    s.io(chip.rm_tc_bit5);
    s.io(chip.rateratio);
    s.io(chip.samplecnt);
    for (int16_t &v : chip.oldsamples)
        s.io(v);
    for (int16_t &v : chip.samples)
        s.io(v);
    s.io(chip.writebuf_samplecnt);
    s.io(chip.writebuf_cur);
    s.io(chip.writebuf_last);
    s.io(chip.writebuf_lasttime);
    for (opl3_writebuf &w : chip.writebuf) {
        s.io(w.time);
        s.io(w.reg);
        s.io(w.data);
    }
    if (s.isLoading() && (chip.writebuf_cur >= OPL_WRITEBUF_SIZE || chip.writebuf_last >= OPL_WRITEBUF_SIZE))
        s.fail("an FM chip's write buffer past its end");
}

} // namespace

void OPLChip::sync(SavedState &s) {
    s.part(_kind == kOPL3 ? "opl3" : "opl2");
    syncNuked(s, _chip->opl);
    s.io(_index);
    s.io(_opl3Mode);
    s.io(_waveSelect);
    s.io(_waves);
    for (Timer *t : {&_timer1, &_timer2}) {
        s.io(t->preset);
        s.io(t->count);
        s.io(t->running);
        s.io(t->masked);
    }
    s.io(_status);
    s.io(_cycles);
    s.io(_clockSamples);
    s.io(_madeSamples);
    std::vector<std::array<int16_t, 2>> queue(_queue.begin(), _queue.end());
    s.io(queue);
    if (s.isLoading())
        _queue.assign(queue.begin(), queue.end());
    s.io(_previous);
    s.io(_next);
    s.io(_phase);
    s.io(_rate);
}

} // namespace reluva::audio
