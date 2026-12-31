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

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::gamepp {

/**
 * Force Commander's retail program (`focom.exe`) run in the x86 emulator
 * (docs/engines/gamepp/systems/hosting.md), with the mss32.dll and
 * Smush.dll it came with: the install as drive C, the CD with the cut
 * scenes as drive D, and what the game writes going to a save folder.
 */
class GameProcess {
public:
    /**
     * Sets up the process and its stand-ins; nothing is loaded until load().
     * @param gameFolder An install or an import (detection.h), which is
     *        drive D too, for the cut scenes in it.
     * @param saveFolder Where what the game writes goes, and is read back
     *        from first. The settings file and the empty folders setup
     *        makes are made in it.
     * @param mixer DirectMusic's, which has to be there: the program takes
     *        a PC without it for one with DirectX 6, and stops.
     */
    GameProcess(const std::filesystem::path &gameFolder, const std::filesystem::path &saveFolder, audio::Mixer &mixer);
    ~GameProcess();

    /** Loads the C and C++ libraries, the game's DLLs and the program, and runs the libraries' start-up. */
    Error load();
    /**
     * Runs the program from its entry point, on threads of this machine,
     * until it ends or is stopped (Cpu::requestStop, Win32Process::requestExit).
     */
    Error run(uint32_t &exitCode);

    /** The interpreter, the Windows process and the stand-ins it runs with. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::DirectInput &directInput() { return _media->directInput(); }
    x86::DirectSound &directSound() { return *_media->directSound(); }
    ///@}

private:
    std::filesystem::path _gameFolder;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::gamepp
