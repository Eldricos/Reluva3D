// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::x86 {

class Win32Process;

/**
 * Video for Windows' files (AVIFIL32.dll): AVI and wave files read by
 * their streams, and films' frames got from them decoded. Nothing is
 * written (docs/common/x86/avi-file.md).
 */
class AviFile {
public:
    /** Provides the functions to `process`. They point into this object. */
    explicit AviFile(Win32Process &process);
    ~AviFile();

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
