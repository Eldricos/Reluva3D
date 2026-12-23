// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_player.h"

#include <memory>

namespace reluva::x86 {

class Win32Process;

/**
 * WINMM's MIDI output on a synthesizer of Reluva's, played through its
 * mixer: one device, which the MIDI Mapper plays too, for messages
 * (midiOut) and for streams of them in time (midiStream). Without this
 * object a program is told there's no device
 * (docs/common/x86/windows.md).
 */
class MidiOut {
public:
    /**
     * Provides the functions to `process`; the process and the mixer have
     * to outlive their use.
     * @param mixer     Without one there's no device.
     * @param makeSynth The synthesizer; the FM one if there's none given.
     */
    MidiOut(Win32Process &process, audio::Mixer *mixer, audio::MidiPlayer::MakeSynth makeSynth = nullptr);
    ~MidiOut();

private:
    struct State;
    std::unique_ptr<State> _state;
};

} // namespace reluva::x86
