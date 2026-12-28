// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "emulation/pc/dma.h"
#include "emulation/pc/port_bus.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::pc {

/**
 * Creative's Sound Blaster as a program sees it (docs/common/pc/sound-blaster.md):
 * the DSP at its base's 6h, Ah, Ch, Eh and Fh, playing 8- and 16-bit
 * samples by DMA or a byte at a time, its interrupts, and the mixer at 4h
 * and 5h. Its FM chip is the machine's to place, at the base and 388h.
 *
 * Its time is the scheduler's: the DSP takes its samples from the DMA
 * channel as the machine's time reaches them, and its output is made up
 * to the time asked for (produce()), so the same program makes the same
 * sound. On the processor's thread only.
 */
class SoundBlaster : public PortDevice {
public:
    /** Which card: its DSP's version, and what it has. */
    enum class Model {
        kSb20,   ///< DSP 2.01: 8-bit mono, high-speed DMA; an OPL2; no mixer
        kSbPro,  ///< DSP 3.00: 8-bit stereo by the mixer; two OPL2s (an OPL3 here); the Pro's mixer
        kSbPro2, ///< DSP 3.02: as the Pro, with an OPL3
        kSb16,   ///< DSP 4.05: 8- and 16-bit, mono and stereo, at any rate; an OPL3; the 16's mixer
    };
    struct Settings {
        Model model = Model::kSb16;
        uint16_t base = 0x220;
        int irq = 5;
        int dma = 1;     ///< 8-bit samples' channel
        int highDma = 5; ///< 16-bit samples' channel, the 16's
    };
    /** Its output's frames a second, stereo. */
    static constexpr int kOutputRate = 44100;

    SoundBlaster(Scheduler &scheduler, Dma &dma, const Settings &settings);
    SoundBlaster(const SoundBlaster &) = delete;
    SoundBlaster &operator=(const SoundBlaster &) = delete;

    /** Puts its DSP and mixer on the bus: the base's 4h to Fh but 8h and 9h, the FM chip's. */
    void map(PortBus &bus);
    const Settings &settings() const { return _settings; }
    /**
     * BLASTER's value, as its setup puts it in AUTOEXEC.BAT: "A220 I5 D1
     * H5 T6", with the 16's MPU-401 at `midiPort` if not 0 ("P330").
     */
    std::string blaster(uint16_t midiPort = 0) const;
    /** Whether the card has an OPL3 (else an OPL2). */
    bool hasOpl3() const { return _settings.model != Model::kSb20; }

    /**
     * Its output since the last call, up to the scheduler's now: stereo
     * frames at kOutputRate, interleaved, appended to `out`.
     */
    void produce(std::vector<int16_t> &out);
    /** The mixer's gain for the FM chip, left and right, in 4096ths. */
    std::pair<int, int> fmGain() const;

    /** Its IRQ's level, when it changes. */
    std::function<void(int irq, bool high)> onIrq;
    /** Called with a DSP command it doesn't do, once each. */
    std::function<void(uint8_t command)> onUnsupported;

    uint8_t in(uint16_t port) override;
    void out(uint16_t port, uint8_t value) override;

    /** Its state, saved or loaded (docs/common/pc/state.md). */
    void sync(SavedState &s);

private:
    // A DMA transfer the DSP is making: its samples' kind and its block.
    struct Transfer {
        bool active = false;
        bool sixteen = false; // 16-bit samples, from the high DMA channel
        bool stereo = false;
        bool isSigned = false;
        bool autoInit = false;
        bool input = false;   // recording: silence written to memory
        bool silence = false; // 80h's silence, no DMA
        bool paused = false;
        bool lastBlock = false; // auto-init's exit asked: this block ends it
        uint32_t frameRate = 0; // sample frames a second
        uint32_t units = 0;     // the block's samples (8-bit: bytes; 16-bit: words), each channel's counted
        uint64_t start = 0;     // the cycle frame `startFrame` is at: the block's start, or where it continued
        uint64_t startFrame = 0;
        uint64_t played = 0; // the block's frames taken so far
        Scheduler::Id end;
        bool endSet = false;
    };

    void reset();
    void write(uint8_t value);
    void command();
    void reply(uint8_t value) { _replies.push_back(value); }
    void start(bool sixteen, bool autoInit, bool input, uint32_t units, bool stereo, bool isSigned);
    void startBlock(uint64_t at);
    void blockEnded(uint64_t at);
    void stop();
    uint64_t blockFrames() const;
    void advanceDsp(uint64_t cycle); // takes the block's frames due by `cycle`
    void produceTo(uint64_t cycle);  // output frames due by `cycle`, into _pending
    void raise(bool sixteen);
    void updateIrq();
    uint32_t legacyRate() const;               // frames a second from the time constant
    uint64_t frameCycle(uint64_t frame) const; // the cycle the block's frame starts at
    void takeFrame(); // the block's next sample frame, from the DMA channel, into _left and _right
    void mixerWrite(uint8_t value);
    uint8_t mixerRead() const;
    void mixerReset();
    int voiceGain(bool right) const;
    int masterGain(bool right) const;

    Scheduler &_scheduler;
    Dma &_dma;
    Settings _settings;

    bool _resetHigh = false;
    std::deque<uint8_t> _replies; // what the program reads from Ah
    uint8_t _command = 0;
    std::vector<uint8_t> _parameters;
    size_t _needs = 0; // parameters the command waits for
    bool _inCommand = false;
    uint8_t _timeConstant = 0xd2; // 22 kHz *(guessed: a reset's)*
    uint32_t _rate = 0;           // 41h's and 42h's on the 16, frames a second; 0 since 40h
    uint16_t _blockUnits = 0x7ff; // 48h's, less 1
    bool _speaker = false;
    uint8_t _test = 0;
    bool _irq8 = false;
    bool _irq16 = false;
    bool _line = false;
    std::vector<uint8_t> _told; // unsupported commands named already

    Transfer _transfer;
    int16_t _left = 0; // the sample frame being played
    int16_t _right = 0;
    int16_t _lastLeft = 0; // the one before it
    int16_t _lastRight = 0;
    int16_t _direct = 0; // 10h's level

    uint64_t _frames = 0;          // output frames made since the card started
    uint64_t _origin = 0;          // the cycle output frame 0 is at
    std::vector<int16_t> _pending; // made at a block's end, for produce()

    uint8_t _mixerIndex = 0;
    std::array<uint8_t, 256> _mixer{};
};

} // namespace reluva::pc
