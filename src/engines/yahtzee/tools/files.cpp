// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/tool.h"

#include "engines/yahtzee/host.h"
#include "engines/yahtzee/play_files.h"

#include <cstdio>
#include <filesystem>
#include <system_error>

namespace {

using namespace reluva::tool;
using namespace reluva;

int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool yahtzee files <game folder>\n");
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
    yahtzee::HostOptions options;
    if ((argc != 3 && argc != 4) || (argc == 4 && !yahtzee::selectRetailEdition(options, argv[3]))) {
        std::fprintf(stderr, "usage: reluva-tool yahtzee play-files <game folder> [en|fr|de]\n");
        return 2;
    }
    const std::vector<PlayFiles> files = yahtzee::playFiles(argv[2], options.executable);
    for (const PlayFiles &f : files)
        std::printf("%-14s %3zu files  %s\n", f.what.c_str(), f.count, f.digest.c_str());
    const PlayRelease *release = playRelease(files, yahtzee::playReleases());
    std::printf("release: %s\n", release ? release->name.c_str() : "not a known one");
    return 0;
}

const Commands kCommands("yahtzee",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"play-files", "<game folder> [en|fr|de]",
                              "the files fair play checks, by group, and the edition they are", cmdPlayFiles},
                         });

} // namespace
