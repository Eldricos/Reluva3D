// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::audio {

/**
 * What plays MIDI messages: 16 channels with General MIDI's programs, and
 * its drums on channel 10. Keeps what the channels are set to, and tells
 * the kind of synthesizer that derives from it.
 */
class MidiSynth {
public:
    /** A synthesizer rendering `rate` frames a second. */
    explicit MidiSynth(int rate) : _rate(rate) {}
    virtual ~MidiSynth() = default;

    /** The frames a second it renders. */
    int rate() const { return _rate; }
    /** Takes a channel message; others, and kinds nothing is done for, are ignored. */
    void send(uint8_t status, uint8_t data1, uint8_t data2);
    /** Every note cut, and every channel as at the start. */
    void reset();
    /** Adds `frames` stereo frames to `out` (interleaved), where 1 is full scale. */
    virtual void render(float *out, size_t frames, float gain = 1) = 0;

protected:
    /** What a channel is set to. */
    struct Channel {
        int program = 0;
        int bank = 0; // CC 0 in bits 8 and up, CC 32 below
        int volume = 100;
        int expression = 127;
        int pan = 64;
        int modulation = 0;
        bool sustain = false;
        float bend = 0; // semitones
    };
    /** The channel's settings. */
    const Channel &channel(int index) const { return _channels[size_t(index)]; }

    /** Starts or lets go of a note; a velocity is never 0. */
    ///@{
    virtual void noteOn(int channel, int key, int velocity) = 0;
    virtual void noteOff(int channel, int key) = 0;
    ///@}
    /** Something of the channel's settings changed. */
    virtual void channelChanged(int channel) = 0;
    /** Lets go of all of a channel's notes, or cuts them. */
    ///@{
    virtual void releaseNotes(int channel) = 0;
    virtual void cutNotes(int channel) = 0;
    ///@}

private:
    void control(int channel, int number, int value);

    // The pitch bend's reach, and which parameter data entry sets.
    struct Bend {
        int wheel = 0x2000;
        float range = 2; // semitones
        int parameter = 0x3fff;
    };
    int _rate;
    std::array<Channel, 16> _channels{};
    std::array<Bend, 16> _bends{};
};

} // namespace reluva::audio
