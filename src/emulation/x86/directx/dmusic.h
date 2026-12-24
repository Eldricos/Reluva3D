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
 * DirectMusic up to DirectX 7, whose classes programs make through
 * CoCreateInstance, written from Microsoft's documentation and SDK headers
 * (docs/common/x86/directmusic.md). Its segments, styles, bands and DLS
 * collections are read by the program's loader or its own streams, and
 * played by audio::DmPerformance, whose music time is the sound's.
 */
class DirectMusic {
public:
    /**
     * Stands in for the classes in `process`, wrapping its
     * createComObject: others still go to the one set before. It has to
     * outlive the program's use of them. The music goes to `mixer`, at the
     * volume of `lines`'s wave line (or its own without), and `instruments`
     * play what the program has no collection for.
     */
    DirectMusic(Win32Process &process, audio::Mixer &mixer, std::shared_ptr<const audio::MidiInstruments> instruments,
                std::shared_ptr<SoundLines> lines = nullptr);
    ~DirectMusic();

    struct State;

private:
    std::shared_ptr<State> _s;
};

} // namespace reluva::x86
