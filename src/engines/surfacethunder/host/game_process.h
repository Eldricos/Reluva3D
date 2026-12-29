// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/win32.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace reluva::surfacethunder {

/**
 * The game's own program (Battleship2.exe) and Bink's DLL run in the x86
 * interpreter, as docs/engines/surfacethunder/systems/running.md
 * describes. What they ask of Windows is stood in for by Win32Process and
 * the shared DirectX and DirectPlay stand-ins; what nothing stands in for yet is listed
 * by missingImports() and fails the run when called.
 */
class GameProcess {
public:
    /** Where the program is: drive C:'s root, the game folder. */
    static constexpr const char *kInstallFolder = "C:\\";

    /**
     * Sets up the process: its drives (C: the install, D: the CD, both the
     * game folder, which an import fills with both), the registry as setup
     * leaves it, and the DirectDraw, DirectSound and DirectInput stand-ins.
     * Nothing is loaded until load().
     * @param saveDir Where what the program writes goes, and is read back
     *        from first; empty, it may write nothing.
     */
    GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, uint32_t memoryMb = 256);
    /** Replaces the program's command line's arguments ("-novideo"). Before run(). */
    void setArguments(const std::string &arguments);

    /** Reads and loads binkw32.dll, then Battleship2.exe, from the game folder. */
    Error load();
    /** Runs binkw32.dll's start-up. */
    Error attach();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /**
     * DirectPlay stood in for, made the first time: before run(), for the
     * program to find it. Without it the program finds no DirectPlay and
     * offers no network play; a run that plays none is left without it,
     * as what DirectPlay does on the multiplayer screen takes time on
     * the program's clock, and Classic's fleets are placed by that clock.
     * Its `network` is set before the program lists its connections, for
     * TCP/IP to be offered.
     */
    x86::DirectPlay &useDirectPlay();

    /**
     * Answers the network, if useDirectPlay() was called, at most every
     * 20 ms of the program's clock: for Win32Process::onSlice, so players
     * can join a host whose menus aren't asking.
     */
    void updateNetwork();

    /** The interpreter, the Windows process, and the DirectX stand-ins. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return *_directX; }
    x86::DirectSound &directSound() { return *_directSound; }
    x86::DirectInput &directInput() { return *_directInput; }
    ///@}

private:
    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectSound> _directSound;
    // The mouse's buttons and the joysticks, which the game reads only
    // from DirectInput.
    std::unique_ptr<x86::DirectInput> _directInput;
    std::unique_ptr<x86::DirectPlay> _directPlay; // made by useDirectPlay()
    std::atomic<uint32_t> _networkAt{0};          // the program's milliseconds at the last updateNetwork()
    const x86::Win32Process::Module *_dll = nullptr;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::surfacethunder
