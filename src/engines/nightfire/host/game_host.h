// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "engines/nightfire/host/layout.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {
class Cpu;
class MediaLibraries;
class Winsock;
} // namespace reluva::x86

namespace reluva::nightfire {

class OfflineNetwork;

/** The key of the launcher's setting for the player's CD key (Reluva's settings, never logged or shown). */
inline constexpr const char *kCdKeySetting = "nightfire_cd_key";
/** Why the game isn't started without a CD key, as the player is told. */
inline constexpr const char *kNoCdKey =
    "James Bond 007: Nightfire needs your own copy's CD key, as the original does, single player too: "
    "enter it in Game Settings, CD Key.";
/**
 * Whether `key` can be passed to the engine: 1 to 255 characters with no
 * blanks or control characters at its ends. Whether it's a valid key is
 * the engine's and the servers' to say, not Reluva's.
 */
bool usableCdKey(const std::string &key);

/**
 * James Bond 007: Nightfire's own DLLs run in the x86 emulator, with
 * Reluva in the launcher's place (docs/engines/nightfire/systems/hosting.md):
 * the install as drive C and the current folder, what the game writes
 * going to a save folder, the registry seeded, Winsock without a network,
 * and the modules the launcher loads placed and started in its order.
 * Then the engine is started through its one export, Sys_EngineAPI, until
 * it asks for something the host doesn't give yet.
 */
class GameHost {
public:
    /** What the game is given, and how it runs. */
    struct Options {
        std::filesystem::path install;
        // Where everything the game writes goes, and is read back from first.
        std::filesystem::path saveFolder;
        // The engine's command line, after the program's name.
        std::string commandLine;
        Display display;
        uint32_t heapMb = Layout::kHeapMb;
        uint32_t membankMb = Layout::kMembankMb;
        // A clock of instructions rather than real time: this many to the
        // millisecond, and a millisecond more each time every thread waits,
        // with a fixed date (0: real time). A run is then the same each time.
        uint32_t instructionsPerMs = 0;
        uint64_t instructionLimit = 0; // 0: none
        // A map to start, as `+map` on the launcher's command line: its
        // console command, once the engine has started.
        std::string map;
        // The player's CD key, passed to the engine at its start
        // (usableCdKey); without one start() refuses ("cdkey"). Never logged.
        std::string cdKey;
        // Frames to run once started, each the engine's frame entry called
        // until the renderer presents (0: none, the run stops once started).
        uint32_t frames = 0;
        // Each line of what's logged: the program's own output, files
        // opened and the network's start-up.
        std::function<void(const std::string &line)> log;
        // Each frame the renderer presents, as Direct3D 8's stand-in shows it.
        std::function<void(const x86::DirectX::Frame &frame)> presented;
    };

    /** Why start() stopped, as a short code and in words. */
    struct Stop {
        // What was asked for that the host doesn't give yet: "renderer"
        // (one of the renderer's calls back), "host" (one of the engine's
        // host block's functions), "menu" (one of GUI.dll's), "import" (a
        // function nothing stands in for). Or it went wrong: "dllmain" (a
        // DLL refused to load), "api" (an export missing or refusing what
        // it was given), "fault", "limit" (Options::instructionLimit),
        // "exit" (the engine asked to quit), "cdkey" (no usable
        // Options::cdKey, kNoCdKey). Or it finished: "started" (the
        // engine's start and its second stage returned, with no frames
        // asked for) or "frames" (Options::frames presented).
        std::string code;
        std::string detail;
    };

    /** Sets up the process, its drive, registry and stand-ins; nothing is loaded until load(). */
    explicit GameHost(Options options);
    ~GameHost();

    /** Maps the launcher's modules (launcherModules()), each where Layout puts it. */
    Error load();
    /**
     * Runs their DllMains in order on the main thread, then hands the
     * engine its host table and starts it, as the launcher would, until
     * it stops (Stop). Once only, after load().
     */
    Stop start();

    /** The modules loaded so far, in order: their names and bases. */
    std::vector<std::pair<std::string, uint32_t>> modules() const;
    /** The instructions run in each module, as Win32Process::instructionsByModule. */
    std::vector<std::pair<std::string, uint64_t>> instructionsByModule() const;
    /** The frames the renderer presented. */
    uint32_t framesPresented() const;
    /** The calls of the engine's frame entry. */
    uint64_t engineFrames() const;
    /** The instructions run, in all. */
    uint64_t instructions() const;
    /** The datagrams the engine sent, all lost. */
    size_t datagramsLost() const;
    /** Where the engine's heap is, and its size (the engine's start's second and third arguments). */
    std::pair<uint32_t, uint32_t> heap() const;

    /** The processor and the Windows process the game runs in. */
    ///@{
    x86::Cpu &cpu() { return *_cpu; }
    x86::Win32Process &process() { return *_process; }
    ///@}

private:
    Options _options;
    std::unique_ptr<x86::Cpu> _cpu;
    std::unique_ptr<x86::Win32Process> _process;
    std::unique_ptr<x86::MediaLibraries> _media;
    std::shared_ptr<OfflineNetwork> _network;
    std::unique_ptr<x86::Winsock> _winsock;
    std::vector<const x86::Win32Process::Module *> _launcherModules; // in launcherModules()'s order
    uint64_t _idleMs = 0;
    Stop _stop;
    uint32_t _heapBase = 0;
    uint32_t _heapSize = 0;
    // What a run that failed with `message` stopped for.
    static Stop stopFor(const std::string &message);
    // Ends the run, once, saying why; what comes after it isn't kept.
    void stop(const std::string &code, const std::string &detail);
    // Calls the game's code from the launcher's part: false, the run
    // stopping, if it fails.
    bool callGuest(uint32_t function, const std::vector<uint32_t> &args, uint32_t &result);
    // `s` in the process's memory.
    uint32_t text(const std::string &s);
    // A function the engine may call that the host doesn't give yet: it stops the run.
    uint32_t missing(const std::string &code, const std::string &what);
    // The launcher's part, on the main thread: each module's DllMain, and
    // after it what the launcher does with that module; 1 once the
    // engine's start has returned.
    uint32_t launch();
    // What the launcher does with the modules once they're loaded, in its
    // order; false if the run stopped there.
    ///@{
    bool startMemoryBank(const x86::Win32Process::Module &platform);
    bool engineApi(const x86::Win32Process::Module &engine);
    bool openRenderer(const x86::Win32Process::Module &render);
    bool startMenus(const x86::Win32Process::Module &gui);
    bool startEngine();
    bool runFrames();
    ///@}
    // The engine's table's entry at `offset`.
    uint32_t engineEntry(uint32_t offset) const;
    // Calls slot `slot` of a C++ object's table, thiscall.
    bool callMethod(uint32_t object, uint32_t slot, const std::vector<uint32_t> &args, uint32_t &result);
    // A function the engine may call that does nothing, cdecl, returning 0.
    uint32_t nothing(const std::string &what);
    // The renderer's virtual base, and a function the engine calls that
    // calls its slot `slot`.
    uint32_t renderBase() const;
    uint32_t renderBaseCall(const std::string &what, uint32_t slot);
    // What the renderer calls to make its window, and what it does.
    uint32_t makeWindowCallback();
    uint32_t makeWindow(uint32_t width, uint32_t height);

    uint32_t _engineApi = 0; // the table Sys_EngineAPI filled
    uint32_t _guiManager = 0;
    // RenderD3D.dll's exports, and the objects they made.
    uint32_t _createRender = 0;
    uint32_t _createFeatures = 0;
    uint32_t _createPlatformInfo = 0;
    uint32_t _createMaterial = 0;
    uint32_t _createViewport = 0;
    uint32_t _createVideoTexture = 0;
    uint32_t _render = 0;
    uint32_t _features = 0;
    uint32_t _platform = 0;
    uint32_t _windowHandle = 0; // where the window's handle is, for the engine
    uint32_t _presented = 0;    // frames the renderer presented
    uint64_t _engineFrames = 0; // the engine's frame entry's calls
};

} // namespace reluva::nightfire
