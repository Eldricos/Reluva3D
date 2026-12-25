// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/mciwnd.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "engines/hosted_machine.h"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace reluva::scoobydoo {

/**
 * Jinx at the Sphinx's own program, Scooby.exe, run in the x86 interpreter
 * (docs/engines/scoobydoo/games/jinx/systems/running.md). The game's
 * folder is drive C:, with the program in its root, and the folder's cd/
 * is the CD in drive D:, as an import lays them out. What nothing stands
 * in for yet is listed by missingImports() and fails the run when called.
 */
class GameProcess {
public:
    /**
     * Sets up the process, its drives, DirectSound and the MCIWnd its
     * logos play in; nothing is loaded
     * until load().
     * @param saveDir Where what the program writes goes, and is read back
     *        from first; empty, it can write nothing.
     * @param machine The processor and Windows the program is told of.
     */
    explicit GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir = {},
                         uint32_t memoryMb = kMemoryMb, const HostedMachine &machine = {});
    /** The program's memory the player gives it, in MB. */
    static constexpr uint32_t kMemoryMb = 256;

    /** Reads and loads Scooby.exe from the game folder. */
    Error load();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectSound &directSound() { return *_media->directSound(); }
    x86::MciWnd &movies() { return _media->movies(); }

private:
    std::filesystem::path _dir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::scoobydoo
