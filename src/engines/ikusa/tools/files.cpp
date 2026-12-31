// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Ikusa commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "devtools/tool.h"
#include "engines/ikusa/galaxyangel/release.h"

#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool ikusa files <game folder>\n");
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

// Verify Game Files, and Missing Content, for a folder that needn't be in
// the library.
int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool ikusa check <game folder>\n");
        return 2;
    }
    namespace game = reluva::ikusa::galaxyangel;
    const std::filesystem::path dir = argv[2];
    const std::vector<reluva::FileCheck> checks = game::fileChecks(dir);
    const reluva::Error err = reluva::verifyFiles(dir, checks);
    if (const std::string missing = game::missingContent(dir); !missing.empty())
        std::printf("%s\n", missing.c_str());
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("version %s: %zu files, every one whole\n", game::versionIn(dir).c_str(), checks.size());
    return 0;
}

const Commands kCommands("ikusa",
                         {
                             {"check", "<game folder>",
                              "read every file of Galaxy Angel's there, against the MD5s its installer has for them",
                              cmdCheck},
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                         });

} // namespace
