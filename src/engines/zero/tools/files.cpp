// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Zero commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "devtools/tool.h"
#include "engines/zero/swbf/detection.h"

#include <cstdio>
#include <filesystem>
#include <system_error>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero files <game folder>\n");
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

// The launcher's Verify Game Files, by the same checks.
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero verify <game folder>\n");
        return 2;
    }
    if (reluva::Error err = reluva::zero::swbf::verifyGameFiles(reluva::zero::swbf::kGameId, argv[2])) {
        std::printf("%s\n", err.message.c_str());
        return 1;
    }
    std::printf("every file the game needs is there, and whole\n");
    return 0;
}

const Commands kCommands("zero",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"verify", "<game folder>", "check a game's files as the launcher does", cmdVerify},
                         });

} // namespace
