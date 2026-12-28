// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::audio {
class Mixer;
class MidiInstruments;
} // namespace reluva::audio

namespace reluva::x86 {

class SoundLines;
class Win32Process;

/**
 * WINMM's MIDI output: a synthesizer the program plays with midiOut
 * messages, or midiStream buffers of timed events
 * (docs/common/x86/midi-out.md).
 */
class MidiOut {
public:
    /**
     * Provides the functions to `process`. The mixer outlives this, and
     * the program's use of it ends before this does. The volume is
     * `lines`'s MIDI line, or its own without.
     */
    MidiOut(Win32Process &process, audio::Mixer &mixer, std::shared_ptr<const audio::MidiInstruments> instruments,
            std::shared_ptr<SoundLines> lines = nullptr);
    ~MidiOut();

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
