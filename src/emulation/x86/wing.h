// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::x86 {

class Win32Process;

/**
 * WinG's 32-bit library, WING32.DLL: bitmaps a program draws into by itself
 * and copies to the screen, on GDI's DIB sections (docs/common/x86/wing.md).
 */
class WinG {
public:
    /** Provides it to `process`, with useEraGdi(), which its brushes and palettes need. */
    explicit WinG(Win32Process &process);
};

} // namespace reluva::x86
