// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Phoenix VR commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "common/play_files.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/play_files.h"

#include <cstdio>
#include <filesystem>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr files <game folder>\n");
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

// The files fair play checks, for the table of releases (playReleases).
int cmdPlayFiles(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr play-files <game folder>\n");
        return 2;
    }
    const std::vector<reluva::PlayFiles> files = reluva::phoenixvr::playFiles(argv[2]);
    for (const reluva::PlayFiles &f : files)
        std::printf("%-10s %4zu files  %s\n", f.what.c_str(), f.count, f.digest.c_str());
    const reluva::PlayRelease *release = reluva::playRelease(files, reluva::phoenixvr::playReleases());
    std::printf("release: %s\n", release ? release->name.c_str() : "not a known one");
    return 0;
}

const Commands kCommands("phoenixvr",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"play-files", "<game folder>",
                              "the files fair play checks, by group, and the release they are", cmdPlayFiles},
                         });

} // namespace
