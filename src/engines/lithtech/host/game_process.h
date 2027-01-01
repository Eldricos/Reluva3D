// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/winsock.h"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace reluva::lithtech {

/**
 * Mini Golf Master 2's own program, client.exe, run in the x86 interpreter
 * as its launcher starts it (docs/engines/lithtech/games/mgm2/systems/running.md).
 * The folder with the game's programs is drive C:. What nothing stands in
 * for is listed by Win32Process::missingImports() and fails the run when
 * called.
 */
class GameProcess {
public:
    /**
     * Sets up the process, its drive and its libraries; nothing is loaded
     * until load().
     * @param gameDir As the launcher has it: an import, or an install.
     * @param saveDir Where what the program writes goes, and is read back
     *        from first; empty, it writes in the game's folder.
     */
    explicit GameProcess(const std::filesystem::path &gameDir, std::filesystem::path saveDir = {});

    /** Reads and loads the program, and Miles, which it plays through. */
    Error load();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);
    /**
     * Whether a hole is being played, rather than a menu, a load or the
     * score of a finished course: it reads its keys in two ways
     * (docs/engines/lithtech/games/mgm2/systems/controls.md). Always false
     * with a cshell.dll other than the one known.
     */
    bool playing();
    /** Asks the program to quit, as closing its window does: it saves its settings, then ends. */
    void close();

    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::DirectInput &directInput() { return _media->directInput(); }
    x86::DirectSound &directSound() { return *_media->directSound(); }

private:
    void pushHarder();

    std::filesystem::path _dir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    std::unique_ptr<x86::Winsock> _sockets;
    const x86::Win32Process::Module *_exe = nullptr;
    uint32_t _shellAt = 0; // where cshell.dll keeps the address of what it knows of the game; 0 until known
};

} // namespace reluva::lithtech
