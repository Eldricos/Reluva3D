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

namespace reluva::stacademy {

/** The program that draws in software. */
inline constexpr const char *kProgram = "sfa.exe";
/** The same game drawing its 3D with Direct3D. */
inline constexpr const char *kDirect3DProgram = "sfad3d.exe";

/**
 * The game's own program run in the x86 emulator
 * (docs/engines/stacademy/systems/running.md). The game's folder is drive
 * C:, and drive D: holds whichever of its CDs the program last asked for,
 * from the folder's cd1 to cd5.
 */
class GameProcess {
public:
    /**
     * Sets up the process, its drives, display, sound card and controls;
     * nothing is loaded until load().
     * @param saveDir Where what the program writes goes, and is read back
     *        from first; empty, it can write nothing.
     */
    explicit GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir = {},
                         std::string program = kProgram);

    /** Reads and loads the program, and writes the settings it needs if there are none. */
    Error load();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /**
     * Puts CD `disc` (1 to kDiscCount) in the drive, in place of the one there.
     * @return False, changing nothing, if the game's folder lacks it.
     */
    bool insertDisc(int disc);
    /** The CD in the drive, or 0 for none. */
    int discInDrive() const { return _disc; }

    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return *_directX; }
    x86::DirectSound &directSound() { return *_directSound; }
    x86::Joysticks &joysticks() { return *_joysticks; }

private:
    // Makes the program's request for a CD put it in the drive, as the
    // player would have, and be done.
    Error answerDiscRequests();
    Error writeSettings() const;

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    std::string _program;
    int _disc = 0;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectInput> _directInput;
    std::unique_ptr<x86::Joysticks> _joysticks;
    std::unique_ptr<x86::DirectSound> _directSound;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::stacademy
