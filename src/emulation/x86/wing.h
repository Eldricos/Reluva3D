// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>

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

    /**
     * The halftone palette's PALETTEENTRYs: Windows' twenty colours, ten at
     * each end, a cube of six shades each of red, green and blue, and greys;
     * an entry's opposite in number is its opposite in colour.
     */
    static std::array<uint32_t, 256> halftonePalette();
};

} // namespace reluva::x86
