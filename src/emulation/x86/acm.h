// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::x86 {

class Win32Process;

/**
 * Windows' Audio Compression Manager (MSACM32.dll): converts waves between
 * PCM formats, to and from Microsoft and IMA ADPCM, and from MP3 on a
 * machine with its decoder (docs/common/x86/acm.md).
 */
class AudioCompression {
public:
    /**
     * Provides the functions to `process`, which ends its use of them
     * before this ends.
     * @param mp3 Whether there's an MPEG Layer-3 decoder among the drivers,
     *     as from Windows 98 on.
     */
    explicit AudioCompression(Win32Process &process, bool mp3 = false);
    ~AudioCompression();

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
