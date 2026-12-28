// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>

namespace reluva::audio {

/**
 * Yamaha's FM chip as a program on a PC sees it: an OPL2 (YM3812, the
 * AdLib's) or an OPL3 (YMF262, the Sound Blaster Pro 2's and 16's), its
 * ports, status and two timers, its sound from Nuked OPL3
 * (docs/common/audio/opl.md).
 *
 * Time is the machine's to give: nothing here reads a clock, so the same
 * writes and advances make the same status and samples. Not safe to call
 * from two threads at once; whoever shares it between the machine and the
 * mixer locks.
 */
class OPLChip {
public:
    /** Which chip: what ports it has, and what its registers do. */
    enum Kind {
        kOPL2, // two ports: the index at +0, the data at +1
        kOPL3, // four: +0 and +1 for the first register bank, +2 and +3 for the second
    };

    /** The master clock `advance()` counts in, in Hz: the PC's 14.31818 MHz. */
    static constexpr uint64_t kClockRate = 14318180;
    /** Master clock cycles to one of the chip's samples (about 49716 a second). */
    static constexpr uint64_t kCyclesPerSample = 288;

    /** A chip as at power on. */
    explicit OPLChip(Kind kind);
    ~OPLChip();
    OPLChip(const OPLChip &) = delete;
    OPLChip &operator=(const OPLChip &) = delete;

    /** The chip it was made as. */
    Kind kind() const { return _kind; }

    /** As at power on: every register 0, the timers stopped, no sound waiting. */
    void reset();

    /**
     * A write to one of the chip's ports, as an offset from its base (0-1
     * for an OPL2, 0-3 for an OPL3; others are ignored). Taken at once,
     * however soon after the last: the wait the chip needs between writes
     * isn't checked.
     */
    void write(int port, uint8_t value);
    /**
     * A read: the status register at offset 0 (bit 7 IRQ, 6 timer 1's flag,
     * 5 timer 2's), and 0xff at the others.
     */
    uint8_t read(int port) const;
    /** Whether the chip's interrupt line is asserted: the status's bit 7. */
    bool irq() const { return (_status & kIRQ) != 0; }

    /**
     * Moves the chip's time on, in master clock cycles (`kClockRate` a
     * second): its timers count, and the sound it makes in that time is
     * kept for `render()`.
     */
    void advance(uint64_t cycles);
    /** Master clock cycles since `reset()`. */
    uint64_t cycles() const { return _cycles; }

    /**
     * Takes `frames` stereo frames (interleaved) of what the chip has
     * made, resampled to `rate`. When `advance()` hasn't made enough, the
     * chip runs on to make the rest, ahead of its time; it doesn't make it
     * twice.
     */
    void render(int16_t *out, size_t frames, int rate);
    /** The chip's samples made and not yet rendered. */
    size_t queued() const { return _queue.size(); }

    /**
     * Its state, saved or loaded, Nuked OPL3's with it: its pointers,
     * which point into its own structure, as indexes and offsets in it.
     */
    void sync(SavedState &s);

private:
    struct Chip;
    struct Timer {
        uint8_t preset = 0;
        uint8_t count = 0;
        bool running = false;
        bool masked = false;
    };
    static constexpr uint8_t kIRQ = 0x80;

    void writeRegister(int reg, uint8_t value);
    void writeWave(int reg, uint8_t value);
    void writeTimerControl(uint8_t value);
    void tick(Timer &timer, uint8_t flag);
    void makeSample();
    std::array<int16_t, 2> nextSample();

    Kind _kind;
    std::unique_ptr<Chip> _chip;
    int _index = 0;                     // the register the next data write goes to, 0x100 up for the second bank
    bool _opl3Mode = false;             // the OPL3's NEW bit, register 105h
    bool _waveSelect = false;           // the OPL2's WSE bit, register 01h's bit 5
    std::array<uint8_t, 0x20> _waves{}; // the OPL2's registers E0h-FFh, held while WSE is off
    Timer _timer1;                      // counts every 4 samples, about 80 µs
    Timer _timer2;                      // every 16, about 320 µs
    uint8_t _status = 0;

    uint64_t _cycles = 0;
    uint64_t _clockSamples = 0; // the samples whole in _cycles
    uint64_t _madeSamples = 0;  // the samples made: ahead of _clockSamples when render() ran on
    std::deque<std::array<int16_t, 2>> _queue;
    std::array<int16_t, 2> _previous{};
    std::array<int16_t, 2> _next{};
    uint64_t _phase = 0; // between _previous and _next, in 1/(288 x rate) of a sample
    int _rate = 0;       // the rate render() was last asked for
};

} // namespace reluva::audio
