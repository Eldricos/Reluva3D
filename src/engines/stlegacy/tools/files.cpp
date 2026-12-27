// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "common/fs.h"
#include "common/verify.h"
#include "devtools/tool.h"
#include "engines/stlegacy/detection.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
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

// Every file in a game's folder, by path, with its size and MD5, then how
// many and their bytes: to compare an import with the install, the folder's
// own names never printed but as they are in the game.
int cmdHashes(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stlegacy hashes <game folder>\n");
        return 2;
    }
    std::error_code ec;
    const std::filesystem::path root = argv[2];
    std::vector<std::pair<std::string, std::filesystem::path>> files;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file())
            files.emplace_back(entry.path().lexically_relative(root).generic_string(), entry.path());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    uint64_t bytes = 0;
    for (const auto &[name, path] : files) {
        const uint64_t size = std::filesystem::file_size(path, ec);
        const std::optional<std::string> md5 = reluva::fs::md5File(path, UINT64_MAX);
        if (ec || !md5) {
            std::fprintf(stderr, "%s: couldn't be read\n", name.c_str());
            return 1;
        }
        bytes += size;
        std::printf("%s %12llu  %s\n", md5->c_str(), static_cast<unsigned long long>(size), name.c_str());
    }
    std::printf("hashes: %zu files, %llu bytes\n", files.size(), static_cast<unsigned long long>(bytes));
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
                             {"hashes", "<game folder>",
                              "list every file in a game's folder, by path, with its size and MD5", cmdHashes},
                             {"verify", "<game folder>",
                              "Verify Game Files: whether the files detection knows the game by are there", cmdVerify},
                         });

} // namespace
