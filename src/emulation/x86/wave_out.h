// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::audio {
class Mixer;
}

namespace reluva::x86 {

class SoundLines;
class Win32Process;

/** A WinMM PCM playback device backed by Reluva's mixer. */
class WaveOut {
public:
    /** Registers WinMM waveOut functions for a host-thread process. The mixer, when set, outlives the device. The volume is
     * `lines`'s wave line, or its own without. */
    WaveOut(Win32Process &process, audio::Mixer *mixer, std::shared_ptr<SoundLines> lines = nullptr);
    ~WaveOut();

    /**
     * Has the wave mapper (WAVE_MAPPER, or WAVE_MAPPED) take what the Audio
     * Compression Manager's codecs decode, as Windows' does: Microsoft and
     * IMA ADPCM, and MP3 if `mp3`. Without, it takes PCM alone, as the
     * device does.
     */
    void mapThroughCodecs(bool mp3);

private:
    struct State;
    std::unique_ptr<State> _state;
};

} // namespace reluva::x86
