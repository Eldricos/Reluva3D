// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace reluva::sparkal {

/**
 * Streets of SimCity's own program, Streets.exe, with SMACKW32.DLL, run in
 * the x86 interpreter (docs/engines/sparkal/games/streets/systems/hosting.md):
 * drive C the imported game's folder, its writes kept apart, and drive D
 * the same folder as the CD. What nothing stands in for is listed by the
 * process's missingImports() and ends the run if it's called.
 */
class GameProcess {
public:
    /** The game folder the program is in, an import's; what it writes goes to `saveFolder`, made if it isn't there, with the careers' folder the installer makes. */
    GameProcess(const std::filesystem::path &gameDir, const std::filesystem::path &saveFolder,
                const std::string &commandLine = {});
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
    ///@}

private:
    std::filesystem::path _dir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectSound> _directSound;
    std::unique_ptr<x86::DirectInput> _directInput;
    std::unique_ptr<x86::Joysticks> _joysticks;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::sparkal
