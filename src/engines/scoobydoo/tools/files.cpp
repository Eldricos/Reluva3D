// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "devtools/tool.h"
#include "engines/scoobydoo/host/play_files.h"

#include <cstdio>
#include <filesystem>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo files <game folder>\n");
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

int cmdPlayFiles(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo play-files <game folder>\n");
        return 2;
    }
    const std::vector<PlayFiles> files = scoobydoo::playFiles(argv[2], {});
    for (const PlayFiles &f : files)
        std::printf("%-14s %3zu files  %s\n", f.what.c_str(), f.count, f.digest.c_str());
    const PlayRelease *release = playRelease(files, scoobydoo::playReleases());
    std::printf("release: %s\n", release ? release->name.c_str() : "not a known one");
    return 0;
}

const Commands
    kCommands("scoobydoo",
              {
                  {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                  {"play-files", "<game folder>", "the files fair play checks, and the release they are", cmdPlayFiles},
              });

} // namespace
