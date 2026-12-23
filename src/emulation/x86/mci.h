// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::audio {
class Mixer;
class MidiInstruments;
} // namespace reluva::audio

namespace reluva::x86 {

class CdAudio;
class SoundLines;
class Win32Process;

/**
 * WINMM's Media Control Interface: `cdaudio`, `waveaudio`, `sequencer`
 * (MIDI files) and `avivideo` devices, driven by messages
 * (mciSendCommandA) or by text ("play intro.avi wait", mciSendStringA).
 * See docs/common/x86/mci.md.
 */
class Mci {
public:
    /** What the PC has to play on. */
    struct Machine {
        CdAudio *cd = nullptr; // null, and there's no cdaudio device
        // Where waves go; none, and there's no waveaudio device. Movies'
        // sound goes there too, but they play without it.
        audio::Mixer *waveMixer = nullptr;
        // Where MIDI files go, and what they're played on; none, and there's
        // no sequencer.
        audio::Mixer *midiMixer = nullptr;
        std::shared_ptr<const audio::MidiInstruments> instruments;
    };
    /**
     * Provides the functions to `process`. What `machine` points to
     * outlives this. Volumes are `lines`'s, or its own without.
     */
    Mci(Win32Process &process, Machine machine, std::shared_ptr<SoundLines> lines = nullptr);
    ~Mci();

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
