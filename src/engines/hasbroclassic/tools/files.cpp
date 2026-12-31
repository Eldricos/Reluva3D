// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Hasbro Classic Games commands for a game's files. Add a
// command as a function and a line in the table at the end
// (src/devtools/tool.h); add a file to reluva_add_engine_tools in the
// engine's CMakeLists.txt.

#include "devtools/tool.h"
#include "engines/hasbroclassic/detection.h"

#include <cstdio>
#include <filesystem>
#include <system_error>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool hasbroclassic files <game folder>\n");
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

// What Verify Game Files and Missing Content say in the launcher.
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool hasbroclassic verify <game folder>\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    const auto checks = reluva::hasbroclassic::gameFileChecks(root);
    if (reluva::Error err = reluva::verifyFiles(root, checks)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("%zu files checked, all as they should be\n", checks.size());
    if (const std::string missing = reluva::hasbroclassic::missingContent(root); !missing.empty())
        std::printf("%s\n", missing.c_str());
    return 0;
}

const Commands
    kCommands("hasbroclassic",
              {
                  {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                  {"verify", "<game folder>", "check a game's files, and say what of its CD's isn't there", cmdVerify},
              });

} // namespace
