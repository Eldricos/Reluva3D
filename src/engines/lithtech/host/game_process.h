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
#include <string>
#include <vector>

namespace reluva::lithtech {

/**
 * Mysterious Journey II's own program, Lithtech.exe, run in the x86
 * emulator (docs/engines/lithtech/games/mj2/systems/running.md). The game's
 * folder is drive C:, with the program in its root.
 */
class GameProcess {
public:
    /** The world with the largest file starts in 96: the rest is room for a long game. */
    static constexpr uint32_t kUsualMemoryMb = 512;

    /**
     * Sets up the process, its drive and its libraries; nothing is loaded
     * until load().
     * @param saveDir Where what the program writes goes, and is read back
     *        from first; empty, a folder that goes with the process.
     */
    explicit GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir = {},
                         uint32_t memoryMb = kUsualMemoryMb);

    /**
     * Loads Lithtech.exe from the game folder, and the libraries of the
     * game's that it imports.
     * @param arguments Added to its command line, as MJ2.exe gives it.
     */
    Error load(const std::string &arguments = {});
    /**
     * Runs the libraries' start-up and the program, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::DirectSound &directSound() { return *_media->directSound(); }

private:
    Error loadFile(const std::string &name, const x86::Win32Process::Module *&out);

    // A folder for what the program writes when it isn't to be kept: the
    // game's own is never written to. It goes after the process, which may
    // have files there open.
    struct Scratch {
        std::filesystem::path path; // empty: none
        Scratch() = default;
        ~Scratch();
        Scratch(const Scratch &) = delete;
        Scratch &operator=(const Scratch &) = delete;
        Error make();
    };

    std::filesystem::path _dir;
    Scratch _scratch;
    Error _failed; // of making it: load() says so
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::Winsock> _sockets;
    std::unique_ptr<x86::MediaLibraries> _media;
    std::vector<const x86::Win32Process::Module *> _libraries; // in the order they start
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::lithtech
