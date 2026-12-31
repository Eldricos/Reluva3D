// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/dplay.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/win32.h"
#include "engines/legochess/play_settings.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

namespace reluva::audio {
class MidiInstruments;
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
     * @param instruments what the music plays on; null for Reluva's own.
     */
    GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, const PlaySettings &settings,
                audio::Mixer *music = nullptr, std::shared_ptr<const audio::MidiInstruments> instruments = nullptr);

    /** Reads and loads the program from the game folder. */
    Error load();
    /**
     * Runs the program from its entry point, returning when it stops.
     * @param exitCode Set to the code it exited with.
     */
    Error run(uint32_t &exitCode);
    /**
     * Gives the program the mouse or a key, on its own thread, with the
     * mouse's place in the picture. A place that's the last one given
     * leaves the pointer where the program has moved it since, but for the
     * event's moveX and moveY.
     */
    void input(const Event &event);
    /**
     * Whether the program has a text field open, which takes every key:
     * always, if it isn't the release whose memory is known. On its thread.
     */
    bool typing() const;

    /**
     * A certificate the program printed (Win32Process::Printer::printed), on
     * its thread; set before run().
     */
    std::function<void(const std::vector<uint32_t> &pixels, int width, int height)> printed;

    /** The interpreter, the Windows process, and the libraries it uses. */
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
    const x86::Win32Process::Module *_exe = nullptr;
    bool _isKnown = false; // the program is the one kCaretTurned is of
    int _mouseX = -1;      // the last place given
    int _mouseY = -1;
    std::atomic<int64_t> _networkAt{0}; // when the network was last answered, in milliseconds
};

} // namespace reluva::legochess
