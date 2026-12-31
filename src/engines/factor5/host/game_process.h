// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace reluva::factor5 {

/**
 * Rogue Squadron 3D's retail program run in the x86 emulator
 * (docs/engines/factor5/games/rogue/systems/hosting.md): the install as
 * drive C, what the game writes going to a save folder, and the CD's two
 * bundles on drive D. Windows and DirectX are the emulator's stand-ins;
 * there's no Glide, and the force feedback library does nothing.
 */
class GameProcess {
public:
    /**
     * Sets up the process and its stand-ins; nothing is loaded until load().
     * @param install The game's install.
     * @param cdData The folder with the CD's two bundles (findCdData).
     * @param saveFolder Where what the game writes goes, read back from there first.
     * @param commandLine Its arguments after the program's name, if any.
     */
    GameProcess(const std::filesystem::path &install, const std::filesystem::path &cdData,
                const std::filesystem::path &saveFolder, const std::string &commandLine = {});

    /** Loads the program from the install; fails if its CD's bundles can't be put in a drive. */
    Error load();
    /**
     * Runs the program until it ends or is stopped (Cpu::requestStop,
     * Win32Process::requestExit), on threads of this machine.
     */
    Error run(uint32_t &exitCode);

    /**
     * Has the program's own log, which it writes for its makers, given to
     * `line` on the program's threads. After load().
     * @return False, changing nothing, if the program isn't release 1.3's.
     */
    bool followLog(std::function<void(const std::string &line)> line);

    /** The interpreter, the Windows process and the stand-ins it runs with. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::DirectSound &directSound() { return *_media->directSound(); }
    x86::DirectInput &directInput() { return _media->directInput(); }
    x86::Joysticks &joysticks() { return _media->joysticks(); }
    ///@}

private:
    std::filesystem::path _install;
    std::filesystem::path _cdData;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    const x86::Win32Process::Module *_exe = nullptr;
    bool _cdInDrive = false;
};

} // namespace reluva::factor5
