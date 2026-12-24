// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"

#include <cstdint>
#include <vector>

namespace reluva::x86 {

class Cpu;
class Win32Process;

/**
 * WINMM's PlaySoundA and sndPlaySoundA: one sound at a time, from a WAV
 * file, the program's memory or its resources
 * (docs/common/x86/play-sound.md).
 */
class SoundPlayer {
public:
    /**
     * Provides both to `process`; it and the mixer have to outlive their use.
     * @param mixer Without one a sound takes its time in silence.
     */
    SoundPlayer(Win32Process &process, audio::Mixer *mixer);
    ~SoundPlayer();
    SoundPlayer(const SoundPlayer &) = delete;
    SoundPlayer &operator=(const SoundPlayer &) = delete;

private:
    uint32_t play(Cpu &c, uint32_t name, uint32_t module, uint32_t flags);
    // The WAV file a call names; empty if there's none.
    std::vector<uint8_t> find(Cpu &c, uint32_t name, uint32_t module, uint32_t flags);
    bool playing() const;
    void stop();

    Win32Process &_process;
    audio::Mixer *_mixer;
    audio::SoundHandle _sound = audio::kNoSound;
    bool _loops = false;
    uint32_t _started = 0; // the process's clock
    uint32_t _length = 0;  // milliseconds; 0: nothing's been played
};

} // namespace reluva::x86
