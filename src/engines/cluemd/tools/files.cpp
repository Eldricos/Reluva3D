// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Clue: Master Detective commands for the game's files.

#include "devtools/tool.h"
#include "engines/cluemd/detection.h"

#include <cstdio>
#include <filesystem>
#include <system_error>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool cluemd files <game folder>\n");
        return 2;
    }
    std::error_code ec;
    const std::filesystem::path root = argv[2];
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file())
            std::printf("%12llu  %s\n", static_cast<unsigned long long>(entry.file_size()),
                        entry.path().lexically_relative(root).generic_string().c_str());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    return 0;
}

// What Verify Game Files says of a folder, whether or not the launcher has it.
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool cluemd verify <game folder>\n");
        return 2;
    }
    if (const reluva::Error err = reluva::cluemd::verifyGameFiles(reluva::cluemd::kGameId, argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("Every file the game needs is there and whole.\n");
    return 0;
}

const Commands kCommands("cluemd",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"verify", "<game folder>", "check a game's files, as Verify Game Files does", cmdVerify},
                         });

} // namespace
