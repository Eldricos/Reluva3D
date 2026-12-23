// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::audio {
class Mixer;
}

namespace reluva::x86 {

class Win32Process;

/** A WinMM PCM playback device backed by Reluva's mixer. */
class WaveOut {
public:
    /** Registers WinMM waveOut functions for a host-thread process. The mixer, when set, outlives the device. */
    WaveOut(Win32Process &process, audio::Mixer *mixer);
    ~WaveOut();

    /**
     * Provides the rest of waveOut's functions too: pausing, the position,
     * looped buffers, and the volume by the device's number. Apart, as the
     * programs that ran before them were met without.
     */
    void provideAll();

private:
    struct State;
    std::unique_ptr<State> _state;
};

} // namespace reluva::x86
