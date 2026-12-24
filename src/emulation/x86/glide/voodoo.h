// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/glide/glide21_x86.h"
#include "emulation/x86/glide/glide3_x86.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::x86 {
class DirectX;
class Win32Process;
} // namespace reluva::x86

namespace reluva::glide {

/**
 * A Voodoo in a hosted program's PC: the three libraries its driver
 * installs, glide.dll, glide2x.dll and glide3x.dll, of which a program uses
 * one, provided to the process. Their pictures are shown as DirectX's are,
 * over the whole screen, or in the window for a Voodoo Rush opened in one.
 */
class Voodoo {
public:
    /** Both have to outlive it. Made before the program is loaded. */
    Voodoo(x86::Win32Process &process, x86::DirectX &directX, const Board &board);

    /** The libraries, oldest first. */
    std::array<GlideDll *, 3> libraries() { return {&_glide21, &_glide2, &_glide3}; }

private:
    void setUp(GlideDll &library);
    void show(GlideDll &library);

    x86::Win32Process &_process;
    x86::DirectX &_directX;
    Glide21Dll _glide21;
    Glide2Dll _glide2;
    Glide3Dll _glide3;
    Surface _picture;
    std::vector<uint32_t> _pixels; // _picture's, as DirectX and windows take them
};

} // namespace reluva::glide
