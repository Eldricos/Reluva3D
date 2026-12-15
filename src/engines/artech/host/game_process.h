// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/win32.h"

#include <filesystem>
#include <memory>

namespace reluva::artech {

/**
 * Wheel of Fortune 2003's own program, Wheel3.exe, run in the x86
 * interpreter (docs/engines/artech/games/wof2003/systems/hosting.md): its
 * threads each on a host thread, what it asks of Windows and DirectX stood
 * in for by the shared code and, where that has nothing, by this engine.
 */
class GameProcess {
public:
    static constexpr const char *kProgram = "Wheel3.exe";

    /**
     * Sets the process up: the game folder as drive C, where the program
     * believes it's installed, and as the CD in drive D; nothing is loaded
     * until load().
     * @param saveFolder Where what the program writes goes, and is read back
     *                   from first; it's made if it isn't there.
     */
    GameProcess(std::filesystem::path gameFolder, const std::filesystem::path &saveFolder);
    ~GameProcess();

    /** Reads and loads Wheel3.exe. */
    Error load();
    /**
     * Runs the program until it ends the process, faults, calls something
     * nothing stands in for, or requestExit() is called.
     * @param exitCode Set to the code it ended with, if it did.
     */
    Error run(uint32_t &exitCode);

    /** The interpreter, the Windows process and the stand-ins it runs with. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return *_directX; }
    x86::DirectSound &directSound() { return *_directSound; }
    ///@}

private:
    std::filesystem::path _folder;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectInput> _directInput;
    std::unique_ptr<x86::DirectSound> _directSound;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::artech
