// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "engines/starfighter/host/registry.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva::starfighter {

/**
 * The game's own code (Europa.exe and its libraries) run in the x86
 * emulator, as docs/engines/starfighter/systems/running.md describes. What
 * it calls that nothing stands in for is listed by the process's
 * missingImports(), and fails the run when called.
 */
class GameProcess {
public:
    /**
     * Sets up the process: the install as its drive C, the registry as the
     * installer leaves it, and what stands in for Windows and DirectX.
     * @param installDir The folder with Game in it.
     * @param saveDir Where what the game writes goes, and is read back from
     * first; its registry values too, in registry.txt.
     */
    GameProcess(std::filesystem::path installDir, std::filesystem::path saveDir, DisplaySize display);

    /** Loads the program, and first the libraries it's linked to. */
    Error load();
    /**
     * Runs the libraries' start-up, then the program, returning when it ends.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /** The emulator, the Windows process, and the DirectX and DirectSound stand-ins. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::DirectInput &directInput() { return _media->directInput(); }
    x86::DirectSound &directSound() { return *_media->directSound(); }
    ///@}
    /** Whether the game reads the mouse's movement, with Windows' pointer hidden. */
    bool mouseHeld() const { return _media->directInput().mouseHeld() || !_process->cursorShown(); }

private:
    Error loadFile(const std::string &name);

    std::filesystem::path _dir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    std::vector<const x86::Win32Process::Module *> _libraries; // each after those it needs
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::starfighter
