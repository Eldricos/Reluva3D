// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/bink.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/d3d9.h"
#include "emulation/x86/directx/d3dx9.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/winsock.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/**
 * The game's own program, Legacy.exe, and its network library,
 * NetworkManager.dll, which it imports, in the x86 interpreter, the
 * process set up as a host would for this game
 * (docs/engines/stlegacy/research/program.md). The game's folder is drive
 * C:, the program in its root; what the program writes goes to the save
 * folder, its My Documents there, never to the game's folder. There's no
 * network (WSAStartup says so), its threads run on host threads, its
 * movies are silent, and its clock follows the instructions run, so that
 * a run goes the same way each time, unless Options::hostClock. What
 * nothing stands in for is listed by missingImports() and fails the run
 * when called.
 */
class GameProcess {
public:
    /** How the process is set up. */
    struct Options {
        // DLLs of the game's folder loaded before NetworkManager.dll, each
        // after those of them it imports from, else in this order:
        // msvcr71.dll in place of Reluva's stand-in, msvcp71.dll in place
        // of Reluva's own, or one nothing stands in for. Not the two above,
        // which are always loaded, nor d3dx9_27.dll or binkw32.dll, whose
        // stand-ins are bound first.
        std::vector<std::string> ownDlls;
        uint32_t memoryMb = 1024;
        // The program's clock is the host's: its milliseconds, date and time
        // stamps go by this machine's time, as for play, and no two runs go
        // the same way. Else they follow the instructions run.
        bool hostClock = false;
    };

    /**
     * Sets up the process; nothing is loaded until load().
     * @param saveDir Where what the program writes on C: goes, and is read
     *        back from first. Required, and outside the game's folder:
     *        without one, a drive's writes go to the drive's own folder,
     *        the game's. load() fails if it isn't so.
     */
    GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, Options options);
    ~GameProcess();
    GameProcess(const GameProcess &) = delete;
    GameProcess &operator=(const GameProcess &) = delete;

    /**
     * Loads Reluva's MSVCP71.dll (unless Options names the game's), then
     * reads and loads the DLLs Options names, NetworkManager.dll and
     * Legacy.exe from the game's folder, in that order, as Windows binds a
     * DLL's imports to those loaded before it; Reluva's MSVCP71 after the
     * game's msvcr71.dll if that's named.
     */
    Error load();
    /**
     * Starts the program as Windows would: each DLL's start-up (DllMain)
     * in the order loaded, then the program's, until the process ends.
     * @param exitCode The code it ended with.
     */
    Error start(uint32_t &exitCode);

    /**
     * Has the program's clock go by this machine's from now on, its
     * milliseconds carrying on from the instructions' count, so that a run
     * can be steered the same way each time and then timed as played. The
     * date stays fixed. Nothing with Options::hostClock, or once done; from
     * the thread running the program.
     */
    void hostClockFromNow();

    /** The processor the program runs on. */
    x86::Cpu &cpu() { return *_cpu; }
    /** Its Direct3D 9, which records what the program draws. */
    x86::Direct3d9 &direct3d() { return *_d3d9; }
    /** Its D3DX9, which makes its textures and effects. */
    const x86::D3dx9 &d3dx() const { return *_d3dx9; }
    /** The Windows process the program runs in. */
    x86::Win32Process &process() { return *_process; }
    /** The DLLs load() loaded, in order: their start-ups run in this order. */
    const std::vector<const x86::Win32Process::Module *> &dlls() const { return _dlls; }
    /** Legacy.exe, once loaded; else null. */
    const x86::Win32Process::Module *program() const { return _program; }
    /** The file a module load() loaded came from, relative to the game's folder; empty for any other. */
    std::string fileOf(const x86::Win32Process::Module &module) const;
    /** Whether the module is Reluva's own MSVCP71.dll, which load() loaded. */
    bool isReluvas(const x86::Win32Process::Module &module) const { return &module == _cppLibrary; }
    /**
     * Whether `path` is `folder` or inside it, by their real paths (links
     * followed, `..` taken out), so that it isn't written to.
     */
    static bool within(const std::filesystem::path &folder, const std::filesystem::path &path);

private:
    std::filesystem::path _gameDir;
    std::filesystem::path _saveDir;
    Options _options;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    std::unique_ptr<x86::Winsock> _winsock;
    std::unique_ptr<x86::Direct3d9> _d3d9;
    std::unique_ptr<x86::D3dx9> _d3dx9;
    std::unique_ptr<x86::Bink> _bink;
    uint64_t _idleMs = 0;
    // hostClockFromNow's: the milliseconds then, and when; set before the flag.
    std::atomic<bool> _hostFrom{false};
    uint64_t _hostBase = 0;
    std::chrono::steady_clock::time_point _hostAt;
    std::vector<const x86::Win32Process::Module *> _dlls;
    const x86::Win32Process::Module *_program = nullptr;
    const x86::Win32Process::Module *_cppLibrary = nullptr; // Reluva's MSVCP71
    bool _ownCppLibrary = false;
    std::vector<std::pair<const x86::Win32Process::Module *, std::string>> _files;
    Error _setUp = Error::success();

    Error loadFile(const std::string &name, const x86::Win32Process::Module *&out);
    // The DLLs load() loads, in its order (Options::ownDlls).
    std::vector<std::string> loadOrder() const;
};

} // namespace reluva::stlegacy
