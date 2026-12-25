// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy command for probing a mission's DLLs in
// the x86 interpreter, against the game's objects made up
// (missions/mission_probe.h).

#include "devtools/tool.h"
#include "engines/stlegacy/missions/mission_probe.h"
#include "engines/stlegacy/tools/numbers.h"

#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stlegacy;

void usage() {
    std::fprintf(stderr, "usage: reluva-tool stlegacy mission <game folder> [mission|all] [-calls count|all] [-trial] "
                         "[-unload] [-limit instructions] [-first count] [-log] [-quiet]\n");
}

// Runs one mission, or each, to ScriptInit's first call into the game (or
// as far as the options say), and says what it did on the way.
int cmdMission(int argc, char **argv) {
    if (argc < 3) {
        usage();
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    std::string mission = "STL13";
    MissionOptions options;
    size_t shown = 3;
    bool quiet = false;
    bool callsGiven = false;
    for (int a = 3; a < argc; ++a) {
        const std::string arg = argv[a];
        const bool value = a + 1 < argc;
        uint64_t number = 0;
        if (arg == "-calls" && value && std::string(argv[a + 1]) == "all") {
            options.initCalls = -1;
            callsGiven = true;
            ++a;
        } else if (arg == "-calls" && value && wholeNumber(argv[a + 1], number) && number <= INT_MAX) {
            options.initCalls = int(number);
            callsGiven = true;
            ++a;
        } else if (arg == "-trial") {
            options.trial = true;
        } else if (arg == "-unload") {
            options.unload = true;
        } else if (arg == "-limit" && value && wholeNumber(argv[a + 1], number) && number > 0) {
            // Never none: a mission's code that loops for ever would hang the tool.
            options.instructionLimit = number;
            ++a;
        } else if (arg == "-first" && value && wholeNumber(argv[a + 1], number)) {
            shown = size_t(number);
            ++a;
        } else if (arg == "-log") {
            options.log = [](const std::string &stage, const std::string &call) {
                std::printf("[%s] %s\n", stage.c_str(), call.c_str());
            };
            shown = 0;
        } else if (arg == "-quiet") {
            quiet = true;
        } else if (a == 3 && arg[0] != '-') {
            mission = arg;
        } else {
            usage();
            return 2;
        }
    }
    // A trial is of the mission as ScriptInit leaves it.
    if (options.trial && !callsGiven)
        options.initCalls = -1;
    if (quiet)
        options.keptCalls = 0;

    std::vector<std::string> names{mission};
    if (mission == "all") {
        if (Error e = missionNames(argv[2], names)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }
    }
    std::vector<MissionReport> reports;
    for (const std::string &name : names) {
        MissionReport report = probeMission(argv[2], name, options);
        if (quiet)
            std::printf("%s\n", summary(report).c_str());
        else
            std::fputs(describe(report, shown).c_str(), stdout);
        reports.push_back(std::move(report));
    }
    if (mission == "all")
        std::printf("%s\n", totals(reports).c_str());
    for (const MissionReport &r : reports)
        if (!r.ok())
            return 1;
    return 0;
}

const reluva::tool::Commands
    kCommands("stlegacy",
              {
                  {"mission",
                   "<game folder> [mission|all] [-calls count|all] [-trial] [-unload] [-limit instructions] "
                   "[-first count] [-log] [-quiet]",
                   "load a mission's script and rules (missions/<mission>S.dsl and R.drl; STL13 if none is "
                   "named) in the x86 interpreter against the game's objects made up, as Legacy.exe loads "
                   "them: the version handshake, the rules registering, then ScriptInit up to its first call "
                   "into the game (-calls answers that many first; all lets it run to its end). Each call is "
                   "logged with its arguments and result: -first shows that many of each stage's (3), -log "
                   "all of them as they're made, -quiet only the summary. -trial then calls each condition, "
                   "action and step once, and the save and load callbacks; -unload the DLLs' DllMain to "
                   "detach. -limit caps each call into the mission's code (50000000 instructions unless given; "
                   "above 0)",
                   cmdMission},
              });

} // namespace
