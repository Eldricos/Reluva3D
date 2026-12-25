// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/fm_instruments.h"
#include "audio/midi_file.h"
#include "engines/carmen/formats/sound.h"

#include <array>
#include <cstdint>
#include <functional>
#include <span>

namespace reluva::carmen {

/**
 * The game's own driver for a card with AdLib's FM chip: a tune's MIDI
 * messages as what's written to the chip's registers
 * (docs/engines/carmen/systems/sound.md).
 */
class AdLib {
public:
    using Instruments = std::array<audio::FMInstrument, kInstruments>;
    using Write = std::function<void(uint8_t reg, uint8_t value)>;
    static constexpr int kLoudest = 15;

    /** Sets the chip up, by way of `write`, which has all that's written from then on. */
    AdLib(const Instruments &instruments, Write write);

    /** Stops every note, and forgets what a tune has set. */
    void reset();
    /** A note on or off, or a program; the driver knows no other. */
    void message(const audio::MidiEvent &event);
    void message(const audio::MidiExclusive &exclusive);
    /** 0, for none, to kLoudest. */
    void setVolume(int volume);

private:
    static constexpr int kVoices = 9;
    static constexpr int kChannels = 16;

    // What a voice plays; a free one has key 0.
    struct Voice {
        uint8_t key = 0;
        uint8_t channel = 0;
    };

    void write(int reg, uint8_t value);
    void noteOn(int channel, int key, int velocity);
    void noteOff(int channel, int key);
    int freeVoice();
    void writeOperator(int slot, const audio::FMOperator &op, bool heard, int velocity);
    void quieten(int slot);

    Instruments _instruments;
    Write _write;
    std::array<uint8_t, 256> _registers{}; // as last written
    std::array<Voice, kVoices> _voices{};
    size_t _nextVoice = 0; // where the search for a free one starts; it goes on from one tune to the next
    std::array<uint8_t, kChannels> _programs{};
    uint16_t _channelsOn = 0xffff;
    int _transpose = 0;
    int _least = 0; // attenuation, by the volume
};

} // namespace reluva::carmen
