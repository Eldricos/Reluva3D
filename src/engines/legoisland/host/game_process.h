// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_folder_layer.h"
#include "common/content_session.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/d3drm.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::legoisland {

/**
 * LEGO Island's own code (ISLE.EXE and LEGO1.DLL) run in the x86
 * interpreter, as docs/engines/legoisland/systems/running.md describes:
 * the DLL loaded, then the program, the DLL's start-up run, then the
 * program's. What they ask of Windows is stood in for by Win32Process and
 * the shared DirectX stand-ins; what nothing stands in for yet is listed
 * by missingImports() and fails the run when called.
 */
class GameProcess {
public:
    /** The folder the installer puts the game in, by its long name and by the short one it writes to the registry. */
    ///@{
    static constexpr const char *kInstallFolder = "C:\\Program Files\\LEGO Island\\";
    static constexpr const char *kInstallFolderShort = "C:\\PROGRA~1\\LEGOIS~1\\";
    ///@}

    /**
     * Sets up the process: its files (the install folder and the CD's
     * drive both the game folder, which an import fills with both), the
     * registry as the installer leaves it, and the DirectDraw,
     * DirectSound and DirectInput stand-ins. Nothing is loaded until
     * load().
     */
    GameProcess(std::filesystem::path gameDir, uint32_t memoryMb = 512);

    /**
     * Where what the program writes in its install folder goes, and is
     * read back from first. Without one, writing isn't allowed.
     */
    void setSaveFolder(std::filesystem::path dir) { _saveDir = std::move(dir); }
    /**
     * A mod profile's folders, read over the game folder below the save
     * folder (findLayeredPath), lowest first. Before load().
     */
    void setLayers(std::vector<ContentFolderLayer> layers) { _layers = std::move(layers); }
    /** The patches the player agreed to (P6.7), applied to each program as it loads. Before load(). */
    void setPatches(std::vector<ContentApprovedPatch> patches) { _patches = std::move(patches); }
    /**
     * One of the settings the program reads from the registry, as
     * `CONFIG.EXE` writes them (systems/running.md): "YES" or "NO" for a
     * yes or no, a number as text. Before load().
     */
    void setSetting(const std::string &name, const std::string &value);

    /**
     * Whether the player turns by the time a frame took, at the speed it
     * turns at 20 frames a second, rather than a set amount each frame, as
     * the original does (systems/running.md); on unless set. Before load().
     */
    void setTurningByTime(bool on) { _turningByTime = on; }
    /** Whether the player turns by time: asked for, and LEGO1.DLL as expected. After load(). */
    bool turningByTime() const { return _turnedByTime; }

    /**
     * Reads and loads LEGO1.DLL, then ISLE.EXE, from the game folder (never
     * a mod's), each patched as it loads.
     */
    Error load();
    /** Runs LEGO1.DLL's start-up. */
    Error attach();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);

    /** The interpreter, the Windows process, and the DirectDraw and DirectSound stand-ins. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    x86::DirectX &directX() { return *_directX; }
    x86::DirectSound &directSound() { return *_directSound; }
    /** WINMM's joysticks: none until the player connects one. */
    x86::Joysticks &joysticks() { return *_joysticks; }
    /** Plugs a joystick in as the first (two axes, four buttons, a hat), or out. */
    void setJoystick(bool present);
    bool joystick() const { return _joystick; }
    ///@}

private:
    std::optional<std::filesystem::path> mapPath(const std::string &windowsPath, bool forWriting) const;

    std::filesystem::path _dir;
    std::filesystem::path _saveDir;
    std::vector<ContentFolderLayer> _layers;
    std::vector<ContentApprovedPatch> _patches;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::DirectX> _directX;
    std::unique_ptr<x86::DirectSound> _directSound;
    std::unique_ptr<x86::Joysticks> _joysticks;
    bool _joystick = false;
    std::unique_ptr<x86::Direct3DRM> _retainedMode;
    std::unique_ptr<x86::DirectInput> _directInput;
    const x86::Win32Process::Module *_dll = nullptr;
    const x86::Win32Process::Module *_exe = nullptr;
    bool _turningByTime = true;
    bool _turnedByTime = false;
};

} // namespace reluva::legoisland
