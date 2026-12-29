// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_folders.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/mciwnd.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <filesystem>
#include <functional>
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
     */
    explicit GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir = {}, uint32_t memoryMb = 256);
    /**
     * As above, with a mod profile's folders over the game's (`content`):
     * C: reads them all, and D: each one's cd folder; the patches are
     * made to Scooby.exe as it loads.
     */
    GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, ContentFolderStart content,
                uint32_t memoryMb = 256);

    /** Reads and loads Scooby.exe from the game folder, with the patches agreed to. */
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

    /**
     * Called on the game's thread as a sound starts to play, a line's, the
     * music's or an effect's: its sounds file's number, as the file names
     * itself at 0x18 (10000 HD.MMA, 0 Mummy.MMA), and its entry there.
     * Set before load(), which hooks it where the program's bytes are the
     * release's.
     */
    std::function<void(uint16_t file, uint16_t index)> soundStarted;

private:
    void hookSoundStarted();

    std::filesystem::path _dir;
    std::vector<ContentApprovedPatch> _patches;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::scoobydoo
