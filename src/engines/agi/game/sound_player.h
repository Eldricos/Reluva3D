// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/agi/formats/sound.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace reluva::agi {

/** What the game's sounds are played on. */
enum class SoundDevice {
    kTandy,   ///< A Tandy 1000's sound chip: all four parts.
    kSpeaker, ///< A PC's speaker: the first part alone.
};

/** Where a SoundPlayer sends what it plays: as it stands, nowhere. */
class SoundPorts {
public:
    virtual ~SoundPorts() = default;
    /** A byte for the sound chip. */
    virtual void chip(uint8_t /*value*/) {}
    /** The PC's speaker starts a wave as long as so many ticks of the timer, or is silent. */
    ///@{
    virtual void speaker(uint16_t /*divisor*/) {}
    virtual void speakerOff() {}
    ///@}
};

/**
 * Plays one sound at a time, a sixtieth of a second after another, as the
 * original's timer does (docs/engines/agi/games/mumg/systems/sound.md).
 */
class SoundPlayer {
public:
    /** Plays nothing yet. */
    explicit SoundPlayer(SoundDevice device) : _device(device) {}

    /** What it plays on. */
    SoundDevice device() const { return _device; }
    /** Begins a sound at the next step, in place of any that's playing. */
    void start(std::shared_ptr<const Sound> sound);
    /** Ends the sound, and silences what it was played on. */
    void stop(SoundPorts &ports);
    /** Whether a sound is playing. */
    bool playing() const { return _sound != nullptr; }
    /**
     * The next sixtieth of a second.
     * @param quieter The game's variable 23, how many of the chip's steps to turn it down by.
     */
    void step(uint8_t quieter, SoundPorts &ports);

private:
    /** How far a part has come. */
    struct Part {
        bool going = false;
        uint16_t left = 0; // of the note
        size_t next = 0;   // the note after it
        uint8_t attenuation = 0;
        uint8_t faded = 0; // the attenuation as the note's fading left it
        bool fading = false;
        size_t fade = 0; // how far through the table
    };

    void begin(size_t number, const Note &note, SoundPorts &ports);
    static uint8_t loudness(Part &part, uint8_t quieter);

    SoundDevice _device;
    std::shared_ptr<const Sound> _sound;
    std::array<Part, 4> _parts;
};

} // namespace reluva::agi
