// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "common/verify.h"
#include "devtools/tool.h"
#include "engines/stlegacy/detection.h"

#include <cstdio>
#include <filesystem>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy files <game folder>\n");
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

// Verify Game Files as the launcher runs it: only a missing file fails it
// (gameFileChecks says why).
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy verify <game folder>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    const std::vector<reluva::FileCheck> checks = reluva::stlegacy::gameFileChecks(dir);
    if (reluva::Error e = reluva::verifyFiles(dir, checks)) {
        std::printf("%s\n", e.message.c_str());
        return 1;
    }
    std::printf("%zu files checked, all there\n", checks.size());
    return 0;
}

const Commands kCommands("stlegacy",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"verify", "<game folder>",
                              "Verify Game Files: whether the files detection knows the game by are there", cmdVerify},
                         });

} // namespace
