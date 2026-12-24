// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/win32.h"
#include "engines/xwing/detection.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>

namespace reluva::xwing {

/**
 * X-Wing Alliance's retail program run in the x86 emulator
 * (docs/engines/xwing/games/xwa/systems/hosting.md): the install as drive
 * C, what the game writes going to a save folder, a CD's copy as drive D,
 * and the game's TGSMUSH.DLL as it shipped. Windows, DirectDraw,
 * Direct3D, DirectInput, DirectSound, DirectPlay and the joysticks are the
 * emulator's stand-ins.
 */
class GameProcess {
public:
    /**
     * Sets up the process and its stand-ins; nothing is loaded until load().
     * @param install The game's install.
     * @param cds Its CDs (findCds); CD 1 starts in the drive, or else CD 2.
     * @param saveFolder Where what the game writes goes, read back from there first.
     * @param commandLine Its arguments after the program's name, if any
     *        (`skipintro` leaves out the opening movies).
     */
    GameProcess(const std::filesystem::path &install, const std::array<std::filesystem::path, size_t(kCdCount)> &cds,
                const std::filesystem::path &saveFolder, const std::string &commandLine = {});
    ~GameProcess();

    /**
     * Loads the program and TGSMUSH.DLL from the install, and runs the
     * DLL's start-up. Where the program is release 1.0, its CD check puts
     * the CD it asks for in drive D (insertCd).
     */
    Error load();
    /** Puts CD `number` (1 or 2) in drive D; false if it wasn't found. */
    bool insertCd(int number);
    /**
     * Turns the game's own Direct3D option on (3D acceleration), alone and
     * in multiplayer, as its options screen does; the game saves it. Out of
     * flight, on a thread of the program; does nothing but for release 1.0.
     */
    void useDirect3D();
    /**
     * Before load(): flight in a wider picture of the same height, `across`
     * by `down` in shape, seeing more at the sides (widened()). Its screens
     * stay 640 by 480. Does nothing but for release 1.0.
     */
    void useWidescreen(int across, int down);
    /** The width of a wide picture `height` lines high; 0 if it'd be wider than the game can draw. */
    static int widened(int height, int across, int down);
    /** The CD in drive D: 1 or 2, 0 if none. */
    int cdInDrive() const { return _cdInDrive; }
    /**
     * Whether the player is flying, not in the game's screens: its loop of
     * flight, and nothing else, reads the joystick at every frame. Any
     * thread; always false but for release 1.0.
     */
    bool flying() const;
    /**
     * Runs the program until it ends or is stopped (Cpu::requestStop,
     * Win32Process::requestExit), on threads of this machine.
     */
    Error run(uint32_t &exitCode);

    /** The interpreter, the Windows process and the stand-ins it runs with. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return *_directX; }
    x86::DirectInput &directInput() { return *_directInput; }
    x86::DirectSound &directSound() { return *_directSound; }
    x86::Joysticks &joysticks() { return *_joysticks; }
    x86::DirectPlay &directPlay() { return *_directPlay; }
    ///@}

private:
    // Calls `call` as the program gets to `address`, if the instruction
    // there, of 5 bytes or more and none of them relative to its place, is
    // `start`; false if it isn't.
    bool hook(uint32_t address, std::span<const uint8_t> start, const char *name, std::function<void(x86::Cpu &)> call);
    Error loadModule(const char *name, const x86::Win32Process::Module *&module);

    std::filesystem::path _install;
    std::array<std::filesystem::path, size_t(kCdCount)> _cds;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectInput> _directInput;
    std::unique_ptr<x86::DirectSound> _directSound;
    std::unique_ptr<x86::Joysticks> _joysticks;
    std::unique_ptr<x86::DirectPlay> _directPlay;
    std::atomic<int64_t> _networkAt{0}; // when the network was last answered, in milliseconds of the machine's clock
    const x86::Win32Process::Module *_exe = nullptr;
    int _cdInDrive = 0;
    int _across = 0; // the wide picture's shape; 0, none
    int _down = 0;
    bool _release10 = false;          // its code is where this release's is
    std::atomic<int64_t> _flewAt{-1}; // when flight last read the joystick, in milliseconds of the machine's clock
};

} // namespace reluva::xwing
