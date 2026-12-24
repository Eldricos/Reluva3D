// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::x86 {

class Win32Process;

/**
 * Video for Windows' codecs (MSVFW32.dll): the Installable Compression
 * Manager's functions and messages, by which programs decode films' frames
 * themselves, and DrawDib, which draws them
 * (docs/common/x86/video-compression.md).
 */
class VideoCompression {
public:
    /** Provides the functions to `process`, on its GDI32. They point into this object. */
    explicit VideoCompression(Win32Process &process);
    ~VideoCompression();

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
