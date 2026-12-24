// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Wars: Starfighter commands for the game's files.

#include "devtools/tool.h"
#include "engines/starfighter/detection.h"
#include "engines/starfighter/formats/packfile.h"

#include <cstdio>

namespace {

using namespace reluva::tool;

// Every file in each packfile (.pak, .pmdl), with its size and place.
int cmdPak(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool starfighter pak <packfile>...\n");
        return 2;
    }
    int failed = 0;
    for (int i = 2; i < argc; ++i) {
        reluva::starfighter::Packfile pak;
        if (const reluva::Error err = pak.open(argv[i])) {
            std::fprintf(stderr, "%s: %s\n", argv[i], err.message.c_str());
            failed = 1;
            continue;
        }
        std::printf("%s: %zu files\n", argv[i], pak.entries().size());
        for (const auto &entry : pak.entries())
            std::printf("%10u  0x%08x  %s\n", entry.size, entry.offset, entry.name.c_str());
    }
    return failed;
}

// What the launcher's Verify Game Files says of an install.
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool starfighter verify <game folder>\n");
        return 2;
    }
    if (const reluva::Error err = reluva::starfighter::verifyGame(argv[2])) {
        std::printf("%s\n", err.message.c_str());
        return 1;
    }
    std::printf("every file checked is whole\n");
    return 0;
}

const Commands kCommands("starfighter",
                         {
                             {"pak", "<packfile>...", "list the files in packfiles (.pak, .pmdl)", cmdPak},
                             {"verify", "<game folder>", "check an install as Verify Game Files does", cmdVerify},
                         });

} // namespace
