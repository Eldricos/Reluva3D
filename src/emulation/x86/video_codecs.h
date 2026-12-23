// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::x86 {

class Win32Process;

/**
 * Video for Windows' decompressors for programs that read movies by
 * themselves: MSVFW32's ICOpen, ICSendMessage, ICDecompress and the calls
 * around them, and DrawDibDraw for compressed pictures, on Reluva's
 * decoders (video/frame_decoder.h, docs/common/x86/video-codecs.md).
 */
class VideoCodecs {
public:
    /** Provides the functions to `process`, which has to outlive their use. */
    explicit VideoCodecs(Win32Process &process);
    ~VideoCodecs();

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
