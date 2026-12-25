// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/a3d.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "engines/hosted_machine.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva::netimmerse::alphateam {

/**
 * LEGO Alpha Team's own code (LEGOATeam.exe and the DLLs beside it) run in
 * the x86 interpreter, as
 * docs/engines/netimmerse/games/legoalphateam/systems/running.md plans: each
 * module loaded once the modules it imports from are, its start-up run,
 * then the program's. What the code asks of Windows is stood in for by
 * Win32Process and by this engine.
 */
class GameProcess {
public:
    /** The folder the program believes it was installed in, as the installer puts it. */
    static constexpr const char *kInstallFolder = "C:\\Program Files\\LEGO Media\\Games\\LEGO Alpha Team\\";

    /**
     * Sets up the process, its files and the DirectX, DirectInput and A3D
     * stand-ins; nothing is loaded until load().
     * @param memoryMb The program's memory, in MB (the archives are mapped into it).
     * @param modes The display modes its Options screen can choose from.
     * @param hosted The processor and Windows the program is told of.
     */
    GameProcess(std::filesystem::path gameDir, uint32_t memoryMb = kMemoryMb, x86::DisplayModeChoice modes = {},
                const HostedMachine &hosted = {});
    /** The program's memory the player gives it, in MB. */
    static constexpr uint32_t kMemoryMb = 1024;

    /**
     * Where what the program writes in its install folder goes, and is
     * read back from first (GameTarget::savePath). Without one, writing
     * isn't allowed.
     */
    void setSaveFolder(std::filesystem::path dir) { _saveDir = std::move(dir); }

    /**
     * Reads and loads LEGOATeam.exe and every DLL it needs from the game
     * folder, in an order where each comes after those it imports from.
     * Our stand-in for Visual C++ 6's C++ library is loaded before them.
     * Before them, the display mode Game.txt keeps is added to those
     * offered, in its place among them.
     */
    Error load();
    /** Runs each DLL's start-up, in load order; stops at the first that fails. */
    Error attach();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /** The interpreter, the Windows process and the stand-ins it runs with. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return _media->directX(); }
    x86::A3d &a3d() { return *_media->a3d(); }
    ///@}
    /** Module names in the order they were loaded (the program last). */
    const std::vector<std::string> &loadOrder() const { return _order; }

private:
    void offerSavedMode();

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    std::vector<std::string> _order;
    std::vector<const x86::Win32Process::Module *> _modules;
};

} // namespace reluva::netimmerse::alphateam
