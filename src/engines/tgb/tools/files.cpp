// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Torque Game Builder commands for a game's files. Add a
// command as a function and a line in the table at the end
// (src/devtools/tool.h); add a file to reluva_add_engine_tools in the
// engine's CMakeLists.txt.

#include "common/stream.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/tgb/detection.h"

#include <algorithm>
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
        std::fprintf(stderr, "usage: reluva-tool tgb files <game folder>\n");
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

// The lines of a release's list of files (majestymanor/files.cpp).
int cmdRelease(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool tgb release <game folder>\n");
        return 2;
    }
    std::error_code ec;
    const std::filesystem::path root = argv[2];
    std::vector<std::string> paths;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec)) {
        const std::string path = entry.path().lexically_relative(root).generic_string();
        if (entry.is_regular_file() && reluva::tgb::takenByImport(path))
            paths.push_back(path);
    }
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    std::stable_sort(paths.begin(), paths.end());
    for (const std::string &path : paths) {
        std::vector<uint8_t> bytes;
        if (!reluva::readFile(root / path, bytes)) {
            std::fprintf(stderr, "%s can't be read\n", path.c_str());
            return 1;
        }
        std::printf("    {\"%s\", %zu, 0x%08x},\n", path.c_str(), bytes.size(),
                    unsigned(reluva::crc32(bytes.data(), bytes.size())));
    }
    return 0;
}

const Commands kCommands("tgb",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"release", "<game folder>",
                              "list a release's files as Verify Game Files' table has them (majestymanor/files.cpp)",
                              cmdRelease},
                         });

} // namespace
