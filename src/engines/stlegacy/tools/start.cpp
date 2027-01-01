// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy commands for the game's own program in
// the x86 interpreter (host/start_probe.h): `start`, a probe of its start
// by a clock of instructions, and `run`, the program played by this
// machine's clock with input from a script, saying how far and how fast.

#include "common/stream.h"
#include "devtools/tool.h"
#include "emulation/x86/input_script.h"
#include "engines/stlegacy/host/game_process.h"
#include "engines/stlegacy/host/interface_trace.h"
#include "engines/stlegacy/host/start_probe.h"
#include "engines/stlegacy/tools/numbers.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

namespace {

using namespace reluva;
using namespace reluva::stlegacy;

// A folder of its own under the system's for the program's writes, made
// now and removed afterwards; empty if none can be made outside the game's
// folder (the system's may be set to one inside it).
std::filesystem::path freshFolder(const std::filesystem::path &gameDir) {
    std::error_code ec;
    const std::filesystem::path base = std::filesystem::temp_directory_path(ec);
    if (ec || GameProcess::within(gameDir, base))
        return {};
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (int i = 0; i < 100; ++i) {
        const std::filesystem::path dir =
            base / ("reluva-stlegacy-start-" + std::to_string(stamp) + "-" + std::to_string(i));
        if (std::filesystem::create_directory(dir, ec))
            return dir;
    }
    return {};
}

void usage() {
    std::fprintf(stderr, "usage: reluva-tool stlegacy start <game folder> [-save folder] [-own dll]... "
                         "[-limit instructions] [-seconds s] [-calls count] [-imports] [-log]\n");
}

// Runs Legacy.exe's start until the first call nothing stands in for, or
// a limit, and says what it met.
int cmdStart(int argc, char **argv) {
    if (argc < 3) {
        usage();
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    StartOptions options;
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        const bool value = a + 1 < argc;
        uint64_t number = 0;
        if (arg == "-save" && value) {
            options.saveDir = argv[++a];
        } else if (arg == "-own" && value) {
            options.ownDlls.emplace_back(argv[++a]);
        } else if (arg == "-limit" && value && wholeNumber(argv[a + 1], number)) {
            options.instructionLimit = number;
            ++a;
        } else if (arg == "-seconds" && value && seconds(argv[a + 1], options.seconds)) {
            ++a;
        } else if (arg == "-calls" && value && wholeNumber(argv[a + 1], number)) {
            options.lastCalls = size_t(number);
            ++a;
        } else if (arg == "-imports") {
            options.imports = true;
        } else if (arg == "-log") {
            options.log = [](const std::string &line) { std::printf("[call] %s\n", line.c_str()); };
        } else {
            usage();
            return 2;
        }
    }
    std::filesystem::path made;
    if (options.saveDir.empty()) {
        made = freshFolder(argv[2]);
        if (made.empty()) {
            std::fprintf(stderr, "No folder outside the game's could be made for the program's writes: give one "
                                 "with -save\n");
            return 1;
        }
        options.saveDir = made;
    }
    const StartReport report = probeStart(argv[2], options);
    std::fputs(describe(report).c_str(), stdout);
    if (!made.empty()) {
        std::error_code ec;
        std::filesystem::remove_all(made, ec);
    }
    return report.reached() ? 0 : 1;
}

void runUsage() {
    std::fprintf(
        stderr,
        "usage: reluva-tool stlegacy run <game folder> [-save folder] [-input steps] [-script file] "
        "[-seconds s] [-limit instructions] [-window s] [-fixed-clock] [-host-clock-at mark] [-no-profile] [-full] [-files] "
        "[-draws folder] [-log] [-calls count] [-interface file] [-passes n] [-flight pass]\n");
}

// Plays Legacy.exe by this machine's clock, headless, with input from a
// script, and says how far it got and how fast.
int cmdRun(int argc, char **argv) {
    if (argc < 3) {
        runUsage();
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    StartOptions options;
    options.hostClock = true;
    options.profile = true;
    options.window = 2;
    options.seconds = 60;
    options.instructionLimit = 0;
    std::string steps;
    bool full = false;
    std::filesystem::path drawsDir;
    int drawsWritten = 0;
    std::filesystem::path tracePath;
    HostedInterfaceTrace trace;
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        const bool value = a + 1 < argc;
        uint64_t number = 0;
        if (arg == "-save" && value) {
            options.saveDir = argv[++a];
        } else if (arg == "-input" && value) {
            steps += std::string(argv[++a]) + "\n";
        } else if (arg == "-script" && value) {
            std::vector<uint8_t> file;
            if (!readFile(argv[++a], file)) {
                std::fprintf(stderr, "Cannot read %s\n", argv[a]);
                return 1;
            }
            steps += std::string(file.begin(), file.end()) + "\n";
        } else if (arg == "-seconds" && value && seconds(argv[a + 1], options.seconds)) {
            ++a;
        } else if (arg == "-limit" && value && wholeNumber(argv[a + 1], number)) {
            options.instructionLimit = number;
            ++a;
        } else if (arg == "-window" && value && seconds(argv[a + 1], options.window)) {
            ++a;
        } else if (arg == "-fixed-clock") {
            // As the probe's, so that a run goes the same way each time:
            // its report then leaves out the speed, which doesn't.
            options.hostClock = false;
            options.window = 0;
            options.profile = false;
            options.seconds = 0;
        } else if (arg == "-host-clock-at" && value) {
            // Steered by the instruction clock, the same way each time, to
            // that mark, and timed by this machine's from there.
            options.hostClock = false;
            options.hostClockAt = argv[++a];
        } else if (arg == "-draws" && value) {
            drawsDir = argv[++a];
        } else if (arg == "-no-profile") {
            options.profile = false;
        } else if (arg == "-full") {
            full = true;
        } else if (arg == "-log") {
            options.log = [](const std::string &line) { std::printf("[call] %s\n", line.c_str()); };
        } else if (arg == "-calls" && value && wholeNumber(argv[a + 1], number)) {
            options.lastCalls = size_t(number);
            ++a;
        } else if (arg == "-interface" && value) {
            tracePath = argv[++a];
        } else if (arg == "-passes" && value && wholeNumber(argv[a + 1], number)) {
            trace.passes = number;
            ++a;
        } else if (arg == "-flight" && value && wholeNumber(argv[a + 1], number)) {
            trace.flightFrom = number;
            ++a;
        } else if (arg == "-files") {
            options.fileLog = [](const std::string &line) { std::printf("[file] %s\n", line.c_str()); };
        } else {
            runUsage();
            return 2;
        }
    }
    x86::InputScript script;
    if (Error e = x86::InputScript::parse(steps, script)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 2;
    }
    options.input = &script;
    if (!drawsDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(drawsDir, ec);
        options.drawsAtMark = [&](const std::string &mark, const std::string &draws) {
            std::string name = std::to_string(++drawsWritten) + "-";
            for (const char c : mark)
                name += std::isalnum(static_cast<unsigned char>(c)) || c == '-' ? c : '_';
            if (!writeFile(drawsDir / (name + ".txt"), std::vector<uint8_t>(draws.begin(), draws.end())))
                std::fprintf(stderr, "Cannot write %s\n", (drawsDir / (name + ".txt")).string().c_str());
        };
    }
    // The interface's trace, a line each; and a hash of them all, for a record.
    std::FILE *traceFile = nullptr;
    uint64_t traceHash = 14695981039346656037ull;
    uint64_t traceLines = 0;
    if (!tracePath.empty()) {
        traceFile = std::fopen(tracePath.string().c_str(), "wb");
        if (!traceFile) {
            std::fprintf(stderr, "Cannot write %s\n", tracePath.string().c_str());
            return 1;
        }
        trace.line = [&](const std::string &line) {
            std::fputs(line.c_str(), traceFile);
            std::fputc('\n', traceFile);
            for (const char c : line + "\n") {
                traceHash ^= uint8_t(c);
                traceHash *= 1099511628211ull;
            }
            ++traceLines;
        };
        options.watch = [&](GameProcess &game, const std::string &version) { return trace.attach(game, version); };
        script.onInput = [&](const std::string &input) { trace.input(input); };
        options.watchDone = [&] { return trace.done(); };
    }
    std::filesystem::path made;
    if (options.saveDir.empty()) {
        made = freshFolder(argv[2]);
        if (made.empty()) {
            std::fprintf(stderr, "No folder outside the game's could be made for the program's writes: give one "
                                 "with -save\n");
            return 1;
        }
        options.saveDir = made;
    }
    const StartReport report = probeStart(argv[2], options);
    std::fputs(describe(report, !full).c_str(), stdout);
    std::printf("input script: %zu of %zu steps taken\n", script.taken(), script.steps());
    if (traceFile) {
        std::fclose(traceFile);
        std::printf(
            "interface trace: %llu passes, %llu calls, %llu not told by their slot; %llu lines, hash "
            "%016llx\n",
            static_cast<unsigned long long>(std::min(trace.passesSeen(), trace.passes ? trace.passes : UINT64_MAX)),
            static_cast<unsigned long long>(trace.calls()), static_cast<unsigned long long>(trace.untold()),
            static_cast<unsigned long long>(traceLines), static_cast<unsigned long long>(traceHash));
    }
    if (!made.empty()) {
        std::error_code ec;
        std::filesystem::remove_all(made, ec);
    }
    return report.reached() ? 0 : 1;
}

const reluva::tool::Commands
    kCommands("stlegacy",
              {
                  {"start",
                   "<game folder> [-save folder] [-own dll]... [-limit instructions] [-seconds s] [-calls count] "
                   "[-imports] [-log]",
                   "load Legacy.exe and NetworkManager.dll in the x86 interpreter, the process set up as a host "
                   "would, and run their start until the first call nothing stands in for (or a limit: -limit "
                   "instructions in all, 4000000000 unless given, 0 for none; -seconds): what it stopped at, from "
                   "where, after how many instructions, and the modules, threads, files, registry values and "
                   "windows it asked for; -calls names that many of the last stand-ins called (10). Writes go to "
                   "-save, or a folder removed afterwards, never into the game's; -own loads the game's own copy "
                   "of a DLL, each after those it imports from",
                   cmdStart},
                  {"run",
                   "<game folder> [-save folder] [-input steps] [-script file] [-seconds s] [-limit instructions] "
                   "[-window s] [-fixed-clock] [-host-clock-at mark] [-no-profile] [-full] [-files] [-draws folder] "
                   "[-log] [-calls count] [-interface file] [-passes n] [-flight pass]",
                   "play Legacy.exe in the x86 interpreter by this machine's clock, with no window, the input "
                   "given by a script (-input's steps and -script's file: docs/common/x86/windows.md, Input by a "
                   "script), for -seconds (60) or to the script's stop or -limit instructions: how far it got, "
                   "the frames a second over each -window of seconds (2), and where the time went, the program's "
                   "own code, the stand-ins or waiting (-no-profile, not). -fixed-clock runs it by the "
                   "start's clock of instructions instead, the same each time, without the speed, and "
                   "-host-clock-at until the script's mark of that name, the speed timed from there; -full lists "
                   "the files, registry and windows asked for too, -files each file as it's opened, -draws writes "
                   "to that folder the draws of the frame after each mark (where the interface's rectangles are, "
                   "in its 1600x1200), and -log and -calls as start's do. -interface writes to that file each call "
                   "the missions make into the program's interface, with its arguments and answer, and each pass "
                   "of their rules, with the game's variables as it begins and the objects at the first, the JIT "
                   "off, ending the run after -passes passes (0, no end, unless given): what stlegacy play "
                   "-compare reads; -flight adds each craft's flight, its node's place, axes and velocity, each "
                   "pass from that one. Writes go as start's do",
                   cmdRun},
              });

} // namespace
