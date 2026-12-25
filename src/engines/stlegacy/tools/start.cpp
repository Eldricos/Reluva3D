// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy command for probing the start of the
// game's own program in the x86 interpreter (host/start_probe.h). The
// name `run` is kept for running the game, which this isn't.

#include "devtools/tool.h"
#include "engines/stlegacy/host/game_process.h"
#include "engines/stlegacy/host/start_probe.h"
#include "engines/stlegacy/tools/numbers.h"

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
              });

} // namespace
