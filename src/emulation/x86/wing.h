// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::x86 {

class Win32Process;

/**
 * WinG (WinG32.dll), Microsoft's fast bitmaps for Windows 3.1's games and
 * the first of Windows 95's: DIB sections and blits by another name
 * (docs/common/x86/wing.md).
 */
class WinG {
public:
    /** Provides the library to `process`, on its GDI32. */
    explicit WinG(Win32Process &process);
};

} // namespace reluva::x86
