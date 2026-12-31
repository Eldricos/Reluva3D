// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "engines/factor5/host/flight_controls.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::factor5 {

/**
 * Rogue Squadron 3D's retail program run in the x86 emulator
 * (docs/engines/factor5/games/rogue/systems/hosting.md): the install as
 * drive C, what the game writes going to a save folder, and the CD's two
 * bundles on drive D. Windows and DirectX are the emulator's stand-ins;
 * there's no Glide, and IFORCE2.DLL is stood in for too (addForceLibrary).
 */
class GameProcess {
public:
    /**
     * Sets up the process and its stand-ins; nothing is loaded until load().
     * @param install The game's install.
     * @param cdData The folder with the CD's two bundles (findCdData).
     * @param saveFolder Where what the game writes goes, its registry's values too, read back from there first.
     * @param commandLine Its arguments after the program's name, if any.
     * @param forces Whether the controller has force feedback (force()), whatever is connected: the game asks once.
     */
    GameProcess(const std::filesystem::path &install, const std::filesystem::path &cdData,
                const std::filesystem::path &saveFolder, const std::string &commandLine = {}, bool forces = false);

    /** Loads the program from the install; fails without its CD's bundles. */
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

    /**
     * Has the game fly `width` by 480, or the same shape larger (widen).
     * After load(), before run().
     * @return False, changing nothing, if the program isn't release 1.3's.
     */
    bool flyWide(int width);

    /**
     * The player's controller now, at rest if there's none. The game always
     * finds one, by the same name: it looks for them only as it starts, and
     * a pilot made with none has the controller off and nothing set on it,
     * whatever is connected later. The right trigger speeds up, the left
     * brakes. Any thread may call it.
     */
    void setController(GamepadState pad);

    /**
     * The forces the game has its controller give now. Any thread may call it.
     * @param wheel Whether it's a wheel, which gives only what's along X; a pad's rumble has it all.
     */
    GamepadForce force(bool wheel);

    /**
     * Where the game's own pointer is on its screen, while one of its menus
     * has it. Nothing in flight, where the mouse steers instead; as it
     * starts, before the menus; and where pointerKnown() is false.
     */
    std::optional<std::array<int, 2>> pointer() const;
    /** Whether the program is release 1.3, whose pointer's place in memory is known. After load(). */
    bool pointerKnown() const { return _pointerKnown; }

    /**
     * The controls the pilot flies with now, while they do: not in a menu,
     * the one in flight included, nor once a mission is ending. Nothing for
     * any release but 1.3, whose memory is known. After load().
     */
    std::optional<PilotControls> flying() const;

    /** The interpreter, the Windows process and the stand-ins it runs with. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::DirectSound &directSound() { return *_media->directSound(); }
    x86::DirectInput &directInput() { return _media->directInput(); }
    ///@}

private:
    bool matches(uint32_t at, const uint8_t *bytes, size_t count) const;
    void saveRegistry();

    std::filesystem::path _install;
    std::filesystem::path _cdData;
    bool _forces;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    const x86::Win32Process::Module *_exe = nullptr;
    std::filesystem::path _registryFile;
    std::vector<std::string> _registryNames; // the values the game has written
    bool _pointerKnown = false;
    bool _controlsKnown = false;
};

} // namespace reluva::factor5
