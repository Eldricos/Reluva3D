// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/glide/pipeline.h"

#include <memory>
#include <optional>
#include <string>

namespace reluva::x86 {

class DirectX;
class Win32Process;

/**
 * OpenGL 1.1 (opengl32.dll) and GLU 1.2 (glu32.dll), with the extensions cards of 1997 to 1999
 * had, and the parts of GDI that give a window a pixel format: written from
 * its specification and Microsoft's documentation
 * (docs/common/x86/opengl.md). What's drawn goes through Direct3D's pixel
 * code, so in software or on the GPU as DirectX::drawThreads says, and is
 * shown as a window's pictures are (Win32Process::windowDrawn,
 * DirectX::presented).
 */
class OpenGl {
public:
    /**
     * Adds the functions to `process`. They point into this object, so it
     * has to outlive the program's use of them, and `directX` it.
     */
    OpenGl(Win32Process &process, DirectX &directX);
    ~OpenGl();

    /**
     * This library under `dll`'s name as 3dfx's MiniGL is (`3dfxgl.dll`):
     * its strings, texture limit and pixel formats; a window's buffers in
     * a Voodoo's 16 bits, shown on the screen as the board's own output,
     * through its video filter with `videoFilter`
     * (docs/common/x86/opengl.md#3dfxs-minigl).
     * @param drawBy With a board, its triangles are drawn by that Voodoo's
     *        pixel pipeline, as far as it can draw them
     *        (docs/common/x86/opengl.md#drawn-by-the-voodoos-pipeline).
     */
    void provideMiniGl(const std::string &dll, bool videoFilter, const std::optional<glide::Board> &drawBy = {});

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
