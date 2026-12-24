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
#include "emulation/x86/winsock.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace reluva::stacademy {

/** The program that draws in software. */
inline constexpr const char *kProgram = "sfa.exe";
/** The same game drawing its 3D with Direct3D. */
inline constexpr const char *kDirect3DProgram = "sfad3d.exe";

class ProgramCode;

/** The commands for the game to run in one of its frames. */
struct CommandTurn {
    std::deque<int> commands;
    bool held = false; ///< Whether some are held: the next time they're due is 100 ms on.
};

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
     * @param network The network its sockets use; none by default.
     */
    explicit GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir = {},
                         std::string program = kProgram, x86::Winsock::Options network = {});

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

    /** Continues saved game `slot` in place of showing the first main menu. Before load(). */
    void resumeSlot(int slot) { _resumeSlot = slot; }
    /** Called as the saved game starts loading. */
    std::function<void()> resumed;

    /** Called with each message the program and its scripts leave for their makers. Before load(). */
    std::function<void(const std::string &)> message;

    // The game's commands: what its keys do, each a number of its own
    // (docs/engines/stacademy/systems/controls.md).

    /** Whether a command is Reluva's to run, so that the game's own keys for it do nothing. */
    std::function<bool(int command)> commandTaken;
    /**
     * Called once a frame while the game is taking commands, for those to
     * run now.
     * @param heldDue Whether the game would run those of the keys held now,
     *        which it does each 100 ms.
     */
    std::function<CommandTurn(bool heldDue)> takeCommands;
    /** Whether a menu of the bridge's is open, with keys of its own. */
    bool submenuOpen() const;
    /** What a typed key, by the game's code for it, does in the menu that's open, or -1. */
    int submenuCommand(int code) const;
    /** Whether the program was one whose commands were found. */
    bool hasCommands() const { return _commandsHooked; }

    /** Whether the program is in a network game, or looking for one: it has a socket open only then. */
    bool networked() const { return _winsock->inUse(); }

    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return *_directX; }
    x86::DirectSound &directSound() { return *_directSound; }
    x86::Joysticks &joysticks() { return *_joysticks; }

private:
    // Makes the program's request for a CD put it in the drive, as the
    // player would have, and be done.
    Error answerDiscRequests(const ProgramCode &code);
    bool hookCommands(const ProgramCode &code);
    int nextCommand(bool heldDue); // of the frame's, or -1 once they've all been given
    Error hookMainMenu(const ProgramCode &code);
    Error hookMessages(const ProgramCode &code);
    Error writeSettings() const;

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    std::string _program;
    int _disc = 0;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Winsock> _winsock; // before the process, whose threads use it
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectInput> _directInput;
    std::unique_ptr<x86::Joysticks> _joysticks;
    std::unique_ptr<x86::DirectSound> _directSound;
    const x86::Win32Process::Module *_exe = nullptr;
    int _resumeSlot = -1;
    bool _commandsHooked = false;
    std::deque<int> _commands; // the frame's, still to run
    bool _commandsTaken = false;
    uint32_t _tablesOpen = 0; // where the program keeps how many key tables are open
    uint32_t _tables = 0;     // and where each is, from the second's on
    uint32_t _timeNow = 0;    // where it keeps the time
    uint32_t _heldNext = 0;   // and when held commands are next due
};

} // namespace reluva::stacademy
