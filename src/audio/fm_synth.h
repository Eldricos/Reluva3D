// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/fm_instruments.h"
#include "audio/midi_synth.h"

#include <array>
#include <cstdint>
#include <memory>

namespace reluva::audio {

/**
 * MIDI on a Sound Blaster's FM chip, an emulated OPL3: 18 voices, one a
 * note, the oldest giving way when more are asked for
 * (docs/common/audio/fm.md). Needs no instruments from anywhere else.
 */
class FMSynth : public MidiSynth {
public:
    /** A chip rendering `rate` frames a second. */
    explicit FMSynth(int rate);
    ~FMSynth() override;
    void render(float *out, size_t frames, float gain = 1) override;
    /** How many notes are held. */
    int voices() const;

protected:
    void noteOn(int channel, int key, int velocity) override;
    void noteOff(int channel, int key) override;
    void channelChanged(int channel) override;
    void releaseNotes(int channel) override;
    void cutNotes(int channel) override;

private:
    struct Chip;
    struct Voice {
        const FMInstrument *instrument = nullptr; // null: never used
        int channel = 0;
        int key = 0;     // as asked for
        int playing = 0; // as sounded
        int velocity = 0;
        bool down = false;
        bool held = false; // let go of under the sustain pedal
        uint64_t since = 0;
    };
    void writeRegister(int reg, uint8_t value);
    void write(int voice, int reg, uint8_t value);
    void writeOperator(int voice, int reg, bool carrier, uint8_t value);
    void writeSettings(int voice); // what the channel's controllers change
    void writePitch(int voice);
    void release(int voice);
    void cut(int voice);
    int freeVoice() const;

    std::unique_ptr<Chip> _chip;
    std::array<int, 0x200> _written; // what each register was last set to; -1: nothing yet
    std::array<Voice, 18> _voices{};
    uint64_t _clock = 0; // counts notes started and let go
};

} // namespace reluva::audio
