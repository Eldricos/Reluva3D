// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/win32.h"

#include <memory>

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::x86 {

class SoundLines;

/**
 * MSVFW32's MCIWnd, the window Video for Windows plays a movie in, driven
 * by its messages (MCIWNDM_OPEN, GETPOSITION, GETEND...) and MCI's command
 * numbers (MCI_PLAY, MCI_SEEK...) as Microsoft documents them
 * (docs/common/x86/windows.md). Movies are AVI files in a codec
 * video/avi.h decodes. Each frame is drawn into the window once the
 * process's clock reaches it; the sound plays through the mixer.
 */
class MciWnd {
public:
    /**
     * Provides MCIWndRegisterClass to `process`, which has to outlive its
     * use; made before the program is loaded, as imports are bound then.
     */
    explicit MciWnd(Win32Process &process, std::shared_ptr<SoundLines> lines = nullptr);
    ~MciWnd();

    // Where the movies' sound goes; none, and they play in silence.
    audio::Mixer *mixer = nullptr;
    // Whether sound in MP3 is heard (MediaLibraries::Machine::mp3Codec).
    bool mp3 = false;

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
