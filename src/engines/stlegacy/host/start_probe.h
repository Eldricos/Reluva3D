// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/directx/d3d9.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva::x86 {
class InputScript;
}

namespace reluva::stlegacy {

class GameProcess;

/** What a probe of the program's start asks for (reluva-tool stlegacy start). */
struct StartOptions {
    // Where what the program writes goes (GameProcess's save folder).
    std::filesystem::path saveDir;
    // The game's own DLLs to load as well (GameProcess::Options::ownDlls).
    std::vector<std::string> ownDlls;
    // Instructions to run in all, the DLLs' start-ups included, before it's
    // stopped; 0, no limit.
    uint64_t instructionLimit = 4000000000ull;
    // Seconds of this machine's time before it's stopped; 0, no limit.
    double seconds = 0;
    // How many of the last stand-ins called the report names.
    size_t lastCalls = 10;
    // The report lists each module's imports, by what they're bound to.
    bool imports = false;
    // Told of each stand-in called, as it is: its name, and where from.
    std::function<void(const std::string &line)> log;
    // The program's clock goes by this machine's (GameProcess::Options::hostClock).
    bool hostClock = false;
    // Input to give the program, by its clock; not owned, and outliving the
    // probe. Its `stop` ends the run.
    x86::InputScript *input = nullptr;
    // Seconds of this machine's time a line of the report's speed tells of;
    // 0, none.
    double window = 0;
    // Where the time goes, sampled (x86::TimeProfile): in each speed line,
    // and over the run.
    bool profile = false;
    // Told of each file opened as it is, with the program's time and the
    // frames presented by then.
    std::function<void(const std::string &line)> fileLog;
    // With `input`: the input script's mark of this name has the program's
    // clock go by this machine's from then on (GameProcess::hostClockFromNow),
    // and the speed lines begin again there. Empty, none.
    std::string hostClockAt;
    // With `input`: told, for each of the script's marks, of the next frame
    // presented, as describeDraws() has it, with the mark's name.
    std::function<void(const std::string &mark, const std::string &draws)> drawsAtMark;
    // Given the process once it's loaded, before any of it runs, with its
    // release ("1.0"; empty for an unknown one), to watch it run (an
    // interface trace, host/interface_trace.h). An error ends the probe.
    std::function<Error(GameProcess &game, const std::string &version)> watch;
    // With `watch`: asked at each change of thread, true ends the run as
    // the input script's stop does.
    std::function<bool()> watchDone;
};

/**
 * What a probe of the program's start found: how far Legacy.exe got, the
 * process set up as a host would set it up, and what it asked for on the
 * way. Addresses are given as module+offset, then in full; files and
 * registry keys as the program named them.
 */
struct StartReport {
    /** How the run ended. */
    enum class End {
        kSetUp,   // it couldn't be set up: a file missing or not loaded (`message`)
        kUnbound, // at a call nothing stands in for (`function`)
        kLimit,   // at the limit on instructions
        kTime,    // at the limit on seconds
        kFault,   // at another failure: a fault, or a stand-in's own (`message`)
        kExited,  // the program ended the process itself (`exitCode`)
        kScript,  // at the input script's `stop`
        kWatched, // at StartOptions::watchDone
    };
    End end = End::kSetUp;
    std::string message; // why, as the interpreter put it
    std::string release; // "English 1.0", or "an unknown release"
    // Where it was: a DLL's start-up ("NetworkManager.dll's start-up") or the program's ("Legacy.exe").
    std::string stage;
    uint64_t instructions = 0; // run in all; for kUnbound, up to that call
    uint32_t exitCode = 0;
    // kUnbound: the import ("MSVCP71.dll!..."), where it was called from
    // (the return address), on which thread (as GetCurrentThreadId gives
    // it), and the stand-in that called it if the program didn't (`by`).
    std::string function;
    std::string by;
    uint32_t caller = 0;
    std::string callerAt;
    uint32_t thread = 0;
    // kFault: the instruction it stopped at.
    std::string faultAt;
    /**
     * A module loaded, and the file it came from in the game's folder
     * (empty: the program loaded it, or it's Reluva's own).
     */
    struct Module {
        std::string name;
        uint32_t base = 0;
        uint32_t size = 0;
        std::string file;
        bool reluvas = false; // Reluva's own MSVCP71.dll
    };
    std::vector<Module> modules;
    uint64_t standIns = 0;          // stand-ins called
    std::vector<std::string> calls; // the last of them
    // What the program asked for, a line each, in order, a line repeated
    // at once counted rather than repeated.
    std::vector<std::string> libraries; // LoadLibrary, GetModuleHandle, GetProcAddress
    std::vector<std::string> threads;   // threads started, and where
    std::vector<std::string> files;     // files opened, and whether they were there
    std::vector<std::string> lookedFor; // files and folders looked for, and special folders
    std::vector<std::string> registry;  // values read and written
    std::vector<std::string> windows;   // windows made, and looked for
    std::vector<std::string> variables; // environment variables set
    // What it wrote for a debugger or to its console, its message boxes,
    // and what stand-ins said of what they don't do.
    std::vector<std::string> output;
    // What it drew and made: frames presented, the first's and the last's
    // draws and effects, and the Direct3D 9 and D3DX objects made.
    std::vector<std::string> graphics;
    // kUnbound: each thread as it was at that call (Win32Process::describeThreads).
    std::vector<std::string> threadStates;
    // With StartOptions::imports: each module's imports by DLL, and what
    // nothing stands in for.
    std::vector<std::string> imports;
    // With StartOptions::input: each step taken, with the program's time
    // and the frames presented by then.
    std::vector<std::string> steps;
    // With StartOptions::window, and over the whole run: this machine's
    // seconds, the frames and instructions in them, and with
    // StartOptions::profile where the time went. They differ from run to
    // run.
    std::vector<std::string> speed;
    double seconds = 0; // this machine's, for the whole run

    /**
     * Whether the probe did its work: false only for kSetUp. A fault is
     * where the start stops as much as a missing call is, and is recorded.
     */
    bool reached() const { return end != End::kSetUp; }
};

/**
 * Sets up the program's process (GameProcess) on the game's folder, runs
 * its start (the DLLs' start-ups, then the program's) until the first
 * call nothing stands in for, a limit, a failure or its end, and reports
 * what happened. It never writes into the game's folder.
 */
StartReport probeStart(const std::filesystem::path &gameDir, const StartOptions &options);

/**
 * The report as reluva-tool prints it: what it stopped at first, then the
 * rest; `brief`, without the files, folders, registry values, windows and
 * variables asked for (reluva-tool stlegacy run's).
 */
std::string describe(const StartReport &report, bool brief = false);

/**
 * A frame's draws, a line each, to see where the interface puts things
 * with nothing drawn: the effect's pass, and for one drawn from memory the
 * rectangle its vertices cover in the interface's 1600 by 1200 and its
 * first vertex's colour. The interface's vertices begin with a position
 * in clip space and have their colour at +16 (from the draws recorded),
 * placed in the viewport set, of a back buffer `width` by `height`.
 */
std::string describeDraws(const x86::Direct3d9::Frame &frame, uint32_t width, uint32_t height);

} // namespace reluva::stlegacy
