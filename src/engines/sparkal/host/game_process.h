// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/glide/glide2_x86.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/opengl/opengl_x86.h"
#include "emulation/x86/win32.h"
#include "graphics/glide/gpu_renderer.h"
#include "graphics/gpu_compute.h"
#include "graphics/glide/gpu_renderer.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace reluva::sparkal {

/** Which of its renderers the game draws its drives with. */
enum class Renderer {
    /** Its own software renderer: the game finds no 3dfx board. */
    kSoftware,
    /** Glide, on a Voodoo Graphics board Reluva's glide2x.dll serves. */
    kGlide,
    /**
     * OpenGL, which its -o2 switch asks for, on Reluva's opengl32.dll
     * (docs/engines/sparkal/games/streets/systems/opengl.md).
     */
    kOpenGl,
};

/**
 * Streets of SimCity's own program, Streets.exe, with SMACKW32.DLL, run in
 * the x86 interpreter (docs/engines/sparkal/games/streets/systems/hosting.md):
 * drive C the imported game's folder, its writes kept apart, and drive D
 * the same folder as the CD. What nothing stands in for is listed by the
 * process's missingImports() and ends the run if it's called.
 */
class GameProcess {
public:
    /**
     * The game folder the program is in, an import's; what it writes goes
     * to `saveFolder`, made if it isn't there, with the careers' folder the
     * installer makes.
     */
    GameProcess(const std::filesystem::path &gameDir, const std::filesystem::path &saveFolder,
                const std::string &commandLine = {}, Renderer renderer = Renderer::kSoftware);
    ~GameProcess();

    /** Loads SMACKW32.DLL and Streets.exe, and runs the DLL's start-up. */
    Error load();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /** The interpreter, the Windows process, and the DirectX stand-ins. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return *_directX; }
    x86::DirectSound &directSound() { return *_directSound; }
    x86::Joysticks &joysticks() { return *_joysticks; }
    /** Network play: no connection to offer until its `network` is set. */
    x86::DirectPlay &directPlay() { return *_directPlay; }
    /** The Glide stand-in, or null when there's no board. */
    glide::Glide2Dll *glide() { return _glide.get(); }
    /**
     * With the 3dfx renderer, Glide's pixels drawn by the Glide stand-in's
     * GPU backend (graphics/glide/gpu_renderer.h) in place of its software
     * one; with `onComparison`, by both, each frame compared at its buffer
     * swap. Made on the thread the game will run on, before it starts.
     * @param record If not empty, the GPU's work is written there too, up
     *        to 1 GB (gfx::makeRecordingCompute), for a replay.
     * @return False, with `error` saying why, when there's no Glide or no
     *         GPU that can: drawn in software then.
     */
    bool drawGlideOnGpu(std::string &error, std::function<void(const glide::FrameComparison &)> onComparison = {},
                        const std::filesystem::path &record = {});
    /** What draws Glide's pixels: "the processor", or the GPU and its name. */
    const std::string &glideDrawnBy() const { return _glideDrawnBy; }
    /** The GPU drawing Glide's pixels (drawGlideOnGpu), or null; the Glide renderer's, while it is installed. */
    gfx::Compute *glideGpu() const { return _glideGpu; }
    /** What the GPU's batches held (drawGlideOnGpu); all 0 in software. Read on the game's thread. */
    const glide::GpuBatchStats &glideBatches() const { return _glideBatches; }
    /** The OpenGL stand-in, or null unless the game draws with OpenGL. */
    gl::OpenGLDll *openGl() { return _openGl.get(); }
    ///@}
    /**
     * Whether Windows shows the game's pointer: the game hasn't hidden it,
     * and doesn't hold the mouse through DirectInput, which hides it.
     */
    bool pointerShown() const { return _process->cursorShown() && !_directInput->mouseHeld(); }

private:
    void mirrorOn(x86::Cpu &c); // on the game's threads, once its view is made

    std::filesystem::path _dir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectSound> _directSound;
    std::unique_ptr<x86::DirectInput> _directInput;
    std::unique_ptr<x86::Joysticks> _joysticks;
    std::unique_ptr<x86::DirectPlay> _directPlay;
    std::atomic<int64_t> _networkAt{0};  // when the network was last answered, in steady milliseconds
    std::atomic<bool> _mirrorSet{false}; // the drive's view made, its mirror on
    std::unique_ptr<glide::Glide2Dll> _glide;
    std::string _glideDrawnBy = "the processor";
    gfx::Compute *_glideGpu = nullptr; // owned by the Glide renderer
    glide::GpuBatchStats _glideBatches;
    std::unique_ptr<gl::OpenGLDll> _openGl;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::sparkal
