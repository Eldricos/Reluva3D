// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "engines/legochess/play_settings.h"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::legochess {

/**
 * LEGO Chess's own program run in the x86 emulator, on the Windows 98 PC
 * it expects (docs/engines/legochess/systems/running.md): its drives, its
 * settings in the registry, and the libraries it uses.
 */
class GameProcess {
public:
    /**
     * Sets up the process; nothing is loaded until load().
     * @param gameDir the install, with the CD's films beside it.
     * @param saveDir where what the program writes (its players and their
     *        games) goes, and is read back from first.
     * @param music where its MIDI music plays; without one, it finds no
     *        MIDI device.
     */
    GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, const PlaySettings &settings,
                audio::Mixer *music = nullptr);

    /** Reads and loads the program from the game folder. */
    Error load();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);
    /** Gives the program the mouse or a key, on its own thread; the pointer is where it is in the picture. */
    void input(const Event &event);

    /** The interpreter, the Windows process, and its DirectDraw and DirectSound. */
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
    std::unique_ptr<x86::MediaLibraries> _media;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::legochess
