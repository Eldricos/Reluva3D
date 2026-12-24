// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Starfleet Academy commands for a game's files.

#include "devtools/tool.h"
#include "engines/stacademy/detection.h"

#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stacademy files <game folder>\n");
        return 2;
    }
    std::error_code ec;
    const std::filesystem::path root = argv[2];
    std::map<std::string, unsigned long long> files; // by name, so every system lists them alike
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file())
            files[entry.path().lexically_relative(root).generic_string()] = entry.file_size();
    for (const auto &[name, size] : files)
        std::printf("%12llu  %s\n", size, name.c_str());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    return 0;
}

// What the launcher says of the folder: Verify Game Files, and the CDs missing.
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stacademy verify <game folder>\n");
        return 2;
    }
    const reluva::Error err = reluva::stacademy::verifyGameFiles(argv[2]);
    const std::string missing = reluva::stacademy::missingParts(argv[2]);
    std::printf("%s\n", err ? err.message.c_str() : "every file is there and whole");
    if (!missing.empty())
        std::printf("%s\n", missing.c_str());
    return err || !missing.empty() ? 1 : 0;
}

const Commands
    kCommands("stacademy",
              {
                  {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                  {"verify", "<game folder>", "check a game's files, and that its CDs' are there", cmdVerify},
              });

} // namespace
