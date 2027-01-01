// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/winsock.h"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::hasbroclassic {

/**
 * Parker Brothers Classic Card Games' own program, ClassicCard.exe, run in
 * the x86 interpreter
 * (docs/engines/hasbroclassic/games/classiccard/systems/running.md). The
 * game's folder is drive C:, the program in its root, and the folder's cd/
 * is the CD in drive D:, as an import lays them out.
 */
class GameProcess {
public:
    /**
     * Sets up the process, its drives, settings, DirectDraw and sound;
     * nothing is loaded until load().
     * @param saveDir Where what the program writes goes, and is read back
     *        from first; empty, it goes in the game's folder.
     * @param mixer Where its waveOut's sound goes, if anywhere; it has to
     *        outlive this.
     * @param withCd Whether the CD's files are in the drive, if there.
     * @param sockets Windows Sockets', by which it tells the player this
     *        machine's address; null without a network.
     */
    explicit GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir = {},
                         audio::Mixer *mixer = nullptr, bool withCd = true,
                         std::shared_ptr<net::Sockets> sockets = nullptr);

    /** Leaves out the movies it begins with. Before load(). */
    void setSkipOpeningMovies() { _skipOpeningMovies = true; }

    /** Reads and loads SMACKW32.DLL, then ClassicCard.exe, from the game's folder. */
    Error load();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /** The interpreter, the Windows process, and the DirectDraw, DirectSound and DirectPlay stand-ins. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::DirectSound &directSound() { return *_media->directSound(); }
    x86::DirectPlay &directPlay() { return _media->directPlay(); }
    ///@}

private:
    std::filesystem::path _dir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    std::unique_ptr<x86::Winsock> _winsock;
    const x86::Win32Process::Module *_smacker = nullptr;
    const x86::Win32Process::Module *_exe = nullptr;
    bool _skipOpeningMovies = false;
    uint32_t _networkAt = 0; // when the network was last answered, by the program's clock
};

} // namespace reluva::hasbroclassic
