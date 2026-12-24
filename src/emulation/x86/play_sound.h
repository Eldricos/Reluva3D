// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::x86 {

class SoundLines;
class Win32Process;

/**
 * WINMM's PlaySoundA and sndPlaySoundA: one sound at a time, from a file,
 * a resource or memory (docs/common/x86/play-sound.md).
 */
class PlaySound {
public:
    /** Provides the functions to `process`; without a mixer, no sound plays. The mixer outlives this. The
     * volume is `lines`'s wave line, or its own without. */
    PlaySound(Win32Process &process, audio::Mixer *mixer, std::shared_ptr<SoundLines> lines = nullptr);
    ~PlaySound();

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
