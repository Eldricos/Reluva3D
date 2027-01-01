// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace reluva::ikusa::galaxyangel {

/**
 * Galaxy Angel's own code (GA.exe and its engine's five libraries) run in
 * the x86 emulator on a Japanese PC, as
 * docs/engines/ikusa/games/galaxyangel/systems/running.md describes. What
 * nothing stands in for is listed by the process's missingImports(), and
 * fails the run when called.
 */
class GameProcess {
public:
    /**
     * Sets up the process. Nothing is loaded until load().
     * @param saveDir Where what the program writes goes, read back from
     *        first; the game's folder is left as it is. Empty, and the
     *        program can't write.
     * @param movieSound Where the movies' sound goes, which has to outlive
     *        this; null, and they're silent.
     */
    GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *movieSound = nullptr,
                uint32_t memoryMb = 512);

    /** Reads and loads the libraries, then the program, from the game's folder. */
    Error load();
    /**
     * Runs the libraries' start-up, then the program, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /** The emulator, the Windows process, and its DirectX. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::DirectSound &directSound() { return *_media->directSound(); }
    ///@}

private:
    std::filesystem::path _dir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<audio::Mixer> _unheard; // for the movies, without one of the host's
    std::unique_ptr<x86::MediaLibraries> _media;
    std::vector<const x86::Win32Process::Module *> _libraries;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::ikusa::galaxyangel
