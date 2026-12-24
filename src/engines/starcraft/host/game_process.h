// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/joystick.h"
#include "emulation/x86/wave_out.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/winsock.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::audio {
class Mixer;
}

namespace reluva::starcraft {

/** The network the game's IPX goes over; as x86::Winsock's members of the same names. */
struct Network {
    /** Null for none. */
    std::shared_ptr<net::Sockets> sockets;
    uint32_t address = 0;
    std::vector<uint32_t> broadcastTo;
    std::function<void(const std::string &line)> log;
};

/**
 * StarCraft.exe run in the x86 emulator (docs/engines/starcraft/systems/program.md):
 * the install as drive C, what the game writes going to a save folder, and
 * the CDs' files as the drives after it.
 */
class GameProcess {
public:
    /**
     * Sets up the process and its stand-ins; nothing is loaded until load().
     * @param cds The folders with the CDs' INSTALL.EXE, in the drives from D on.
     * @param saveFolder Where what the game writes goes, and is read back from
     *        first; the settings it keeps in the registry are kept there too
     *        (registry.txt).
     * @param mixer Plays waveOut's sound; may be null, and outlives this.
     * @param network What IPX goes over; nothing else is let through.
     */
    GameProcess(const std::filesystem::path &install, const std::vector<std::filesystem::path> &cds,
                const std::filesystem::path &saveFolder, audio::Mixer *mixer, const Network &network = {});
    ~GameProcess();

    /** Loads the program and its libraries from the install, and runs the libraries' start-up. */
    Error load();
    /** Runs the program on threads of this machine until it ends or is stopped. */
    Error run(uint32_t &exitCode);

    /**
     * Whether a mission is on and its keys are commands: no menu open and no
     * message being typed. Never, in a release it doesn't know.
     */
    bool takesCommands() const;

    /** Whether it's on the network, in a game or looking for one. On the program's thread. */
    bool onNetwork() const { return _winsock.inUse(); }

    x86::Cpu &cpu() { return _cpu; }
    x86::Win32Process &process() { return _process; }
    x86::DirectX &directX() { return _directX; }
    x86::DirectSound &directSound() { return _directSound; }

private:
    Error loadModule(const std::string &name, const x86::Win32Process::Module *&module);
    void skipDiscSwaps();
    void loadRegistry();
    void saveRegistry() const;

    std::filesystem::path _install;
    size_t _cds;
    std::filesystem::path _registryFile;
    std::vector<std::pair<std::string, std::string>> _registryNames; // the keys and names of the values the game wrote
    x86::Cpu _cpu;
    x86::Win32Process _process;
    x86::DirectX _directX;
    x86::DirectInput _directInput;
    x86::DirectSound _directSound;
    x86::Joysticks _joysticks;
    x86::WaveOut _waveOut;
    x86::Winsock _winsock;
    const x86::Win32Process::Module *_exe = nullptr;
};

} // namespace reluva::starcraft
