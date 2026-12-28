// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::x86 {

class Win32Process;

/**
 * DCI (DCIMAN32.dll), Microsoft and Intel's way to the screen's own memory
 * from before DirectDraw: the primary surface, which is DirectDraw's here
 * (docs/common/x86/dciman.md).
 */
class DciMan {
public:
    /** Provides the library to `process`, on its DDRAW.dll. Its functions point into this object. */
    explicit DciMan(Win32Process &process);
    ~DciMan();

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
