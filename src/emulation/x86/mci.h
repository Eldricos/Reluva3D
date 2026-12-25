// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_player.h"

#include <memory>

namespace reluva::audio {
class MidiInstruments;
} // namespace reluva::audio

namespace reluva::x86 {

class CdAudio;
class SoundLines;
class Win32Process;

namespace mci {
class State;
} // namespace mci

/**
 * WINMM's Media Control Interface: devices a program opens and plays by
 * commands, as numbers (mciSendCommandA) or words (mciSendStringA). They
 * are `waveaudio` (WAV files), `sequencer` (MIDI files), `avivideo` (AVI
 * movies, in a window) and, over a CdAudio, `cdaudio`
 * (docs/common/x86/mci.md).
 *
 * With host threads, a thread of the process's own shows a movie's frames
 * and tells of what has ended, and commands can wait. Without, the engine
 * calls update(), and no command waits.
 */
class Mci {
public:
    /** What it plays with; all of it optional. */
    struct Options {
        audio::Mixer *mixer = nullptr;          // none: silence, in the same time
        audio::MidiPlayer::MakeSynth makeSynth; // none: the FM one
        CdAudio *cdAudio = nullptr;             // made before, for the same process; none: no such device
        audio::Mixer *midiMixer = nullptr;      // where MIDI files go; none: `mixer`
        // What they're played on, in makeSynth's place, if given.
        std::shared_ptr<const audio::MidiInstruments> instruments = nullptr;
        std::shared_ptr<SoundLines> lines = nullptr; // the program's volumes; none: its own
        // Whether the PC has anything to play them on: without, there's no such device.
        bool waveAudio = true;
        bool sequencer = true;
        // Whether MP3 in WAVE files and films plays (MediaLibraries::Machine::mp3Codec).
        bool mp3 = false;
    };
    /** Provides the functions to `process`; it and what the options name have to outlive their use. */
    Mci(Win32Process &process, Options options);
    ~Mci();

    /** Brings the movies' windows up to the clock, and tells of what has ended. */
    void update();

private:
    class Host;
    std::unique_ptr<Host> _host;
    std::unique_ptr<mci::State> _state;
};

} // namespace reluva::x86
