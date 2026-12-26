// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/wave_out.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva::terraglyph {

/**
 * Phantom of the Knight's own program, Scooby.exe, run in the x86
 * interpreter with Bink's library beside it
 * (docs/engines/terraglyph/systems/running.md). The game's folder is drive
 * C:, with the program in its root, and the folder's cd/ is the CD in
 * drive D:, as an import lays them out. What nothing stands in for yet is
 * listed by missingImports() and fails the run when called.
 */
class GameProcess {
public:
    /**
     * Sets up the process, its drives, and the DirectDraw, DirectSound,
     * DirectInput and waveOut stand-ins; nothing is loaded until load().
     * @param saveDir Where what the program writes goes, and is read back
     *        from first, its registry values among it; empty, it can write
     *        nothing and its registry values last only as long as the run.
     * @param mixer Where waveOut plays, outliving the process; with none
     *        there is no waveOut device.
     */
    explicit GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir = {},
                         audio::Mixer *mixer = nullptr, uint32_t memoryMb = 256);

    /** Reads and loads binkw32.dll, then Scooby.exe, from the game folder. */
    Error load();
    /** Runs the library's start-up. */
    Error attach();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /**
     * Puts the program's own pointer at (x, y) on the screen, as a mouse
     * moved there would. Its pointer takes DirectInput's motion from where
     * it put it last, which the host's own pointer can't follow, so it's
     * put a pixel short and given a pixel's motion. On the program's
     * thread only.
     * @return False before the program has made its input manager.
     */
    bool pointTo(int x, int y);

    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return *_directX; }
    x86::DirectSound &directSound() { return *_directSound; }

private:
    void loadRegistry();
    void saveRegistry() const;

    std::filesystem::path _dir;
    std::filesystem::path _registryFile;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectSound> _directSound;
    std::unique_ptr<x86::DirectInput> _directInput;
    std::unique_ptr<x86::WaveOut> _waveOut;
    const x86::Win32Process::Module *_bink = nullptr;
    const x86::Win32Process::Module *_exe = nullptr;
    std::vector<std::string> _registryNames; // in the order first written
};

} // namespace reluva::terraglyph
