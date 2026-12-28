// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/dma.h"
#include "emulation/pc/port_bus.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reluva::pc {

/**
 * Advanced Gravis's UltraSound as a program sees it
 * (docs/common/pc/ultrasound.md): the GF1's 32 voices playing 8- and
 * 16-bit samples from the card's own memory, with their loops, volume
 * ramps and pans; the memory poked through ports or filled by DMA; its
 * two timers; and their interrupts, on the IRQ and DMA channel its
 * latches give.
 *
 * Its time is the scheduler's: the GF1 serves its voices as the
 * machine's time reaches each of its turns, and its output is made up to
 * the time asked for (produce()), so the same program makes the same
 * sound. On the processor's thread only.
 */
class UltraSound : public PortDevice {
public:
    struct Settings {
        uint16_t base = 0x240;
        int dma = 3;               ///< playback's, and the memory's
        int recordDma = 3;         ///< recording's, which isn't supported
        int irq = 11;              ///< the GF1's
        int midiIrq = 7;           ///< the MIDI port's, in ULTRASND alone
        uint32_t memoryKiB = 1024; ///< 256 to 1024, in 256K banks
    };
    /** Its output's frames a second, stereo. */
    static constexpr int kOutputRate = 44100;
    static constexpr int kVoices = 32;

    UltraSound(Scheduler &scheduler, Dma &dma, const Settings &settings);
    UltraSound(const UltraSound &) = delete;
    UltraSound &operator=(const UltraSound &) = delete;
    ~UltraSound() override;

    /** Puts it on the bus: the base's 0h, 6h, 8h-Bh and Fh, and 100h-107h past it, but 106h. */
    void map(PortBus &bus);
    const Settings &settings() const { return _settings; }
    /** ULTRASND's value, as its setup puts it in AUTOEXEC.BAT: "240,3,3,11,7". */
    std::string ultrasnd() const;
    /**
     * Adds ULTRASND, and ULTRADIR if `ultradir` isn't empty, to a DOS
     * environment's "NAME=value" strings, unless they're there already.
     */
    void addEnvironment(std::vector<std::string> &environment, const std::string &ultradir) const;

    /**
     * Its output since the last call, up to the scheduler's now: stereo
     * frames at kOutputRate, interleaved, appended to `out`.
     */
    void produce(std::vector<int16_t> &out);
    /** The card's memory, for tests. */
    const std::vector<uint8_t> &memory() const { return _memory; }

    /** Its IRQ's level, when it changes. */
    std::function<void(int irq, bool high)> onIrq;
    /** Called with what it doesn't do, once each: "recording", "MIDI". */
    std::function<void(const std::string &what)> onUnsupported;

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    struct Voice {
        uint8_t control = 0x03; // stopped
        uint16_t frequency = 0;
        uint32_t start = 0; // in 512ths of a sample: address lines 19-0 over 9 bits of fraction
        uint32_t end = 0;
        uint32_t current = 0;
        uint8_t rampRate = 0;
        uint8_t rampStart = 0;
        uint8_t rampEnd = 0;
        uint16_t volume = 0; // 12 bits of exponent and mantissa over 4 of fraction
        uint8_t pan = 7;
        uint8_t volumeControl = 0x03; // stopped
    };
    struct Timer {
        uint8_t count = 0;
        bool running = false;
        bool masked = false;
        bool expired = false; // as 2X8 shows it
        bool pending = false; // its IRQ, at 2X6
        Scheduler::Id event;
        bool eventSet = false;
    };

    void reset();
    void writeRegister(uint8_t index, uint16_t value, bool high);
    uint16_t readRegister(uint8_t index);
    uint8_t takeIrqSource();
    void timerData(uint8_t value);
    void startTimer(int i);
    void stopTimer(int i);
    void dmaControl(uint8_t value);
    void moveDma(uint64_t cycle); // what the DMA has moved by `cycle`
    uint32_t dmaAddress() const;
    void advance(uint64_t cycle); // serves the voices till their turns due by `cycle`
    void serve();                 // one turn round the active voices
    void moveVoice(Voice &v);
    void rampVolume(Voice &v);
    int32_t sample(const Voice &v) const;
    uint64_t turnCycle(uint64_t turn) const;
    uint64_t outputCycle(uint64_t frame) const;
    void setActive(int voices);
    void schedulePoll();
    void pollDue(uint64_t at); // the events
    void timerDue(int i, uint64_t at);
    void updateIrq(bool fresh);
    uint8_t peek(uint32_t address) const;
    void report(const std::string &what);

    Scheduler &_scheduler;
    Dma &_dma;
    Settings _settings;
    std::vector<uint8_t> _memory;

    uint8_t _registerControl = 0; // 2XF's, on a 3.4 board: 0 the latches at 2XB
    uint8_t _mixControl = 0x0b;   // line in and out on, latches on, as ULTRINIT leaves it
    int _irqLine = 0;             // the PC's IRQ the GF1's latch drives; 0 for none
    int _dmaChannel = -1;         // its latch's
    uint8_t _page = 0;            // the voice the registers are of
    uint8_t _select = 0;
    uint16_t _dramAddressLow = 0;
    uint8_t _dramAddressHigh = 0;
    uint8_t _resetRegister = 0;
    uint8_t _dmaControlWritten = 0;
    bool _dmaPending = false;
    bool _dmaRunning = false;
    uint32_t _dmaAt = 0;    // where the next byte goes in the card's memory
    uint64_t _dmaFrom = 0;  // the cycle it started at
    uint64_t _dmaDone = 0;  // its transfers since then
    uint64_t _dmaBytes = 0; // bytes since the transfer's start, for the sign bit's byte
    uint16_t _dmaStart = 0;
    uint8_t _sampling = 0;
    uint8_t _samplingRate = 0;
    uint8_t _timerControl = 0; // 45h
    uint8_t _adlibIndex = 0;
    std::array<Timer, 2> _timers{};
    std::array<Voice, kVoices> _voices{};
    int _active = 14;
    bool _line = false;
    bool _raised = false; // a voice's IRQ in the turn just served
    std::vector<std::string> _told;

    // Its turns round the voices: `_turns` served since `_origin`, at
    // 617400 a second over the active voices.
    uint64_t _origin = 0;
    uint64_t _outputOrigin = 0; // the cycle output frame 0 is at
    uint64_t _turns = 0;
    uint64_t _allTurns = 0; // since the card started, for the ramps' rates
    uint64_t _frames = 0;   // output frames made since the card started
    int32_t _heldLeft = 0;  // the last turn's output, which the DACs hold
    int32_t _heldRight = 0;
    std::vector<int16_t> _pending;
    Scheduler::Id _poll;
    bool _pollSet = false;
};

} // namespace reluva::pc
