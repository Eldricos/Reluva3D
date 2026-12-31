// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's LithTech commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "devtools/tool.h"
#include "engines/lithtech/formats/rez_archive.h"

#include <cstdint>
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
        std::fprintf(stderr, "usage: reluva-tool lithtech files <game folder>\n");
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

// An archive's files, each read whole.
int cmdRez(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool lithtech rez <archive>\n");
        return 2;
    }
    reluva::lithtech::RezArchive rez;
    if (reluva::Error err = rez.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::vector<uint8_t> data;
    const std::vector<std::string> names = rez.list();
    for (const std::string &name : names) {
        if (reluva::Error err = rez.read(name, data)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        std::printf("%12zu  %s\n", data.size(), name.c_str());
    }
    std::printf("%zu files\n", names.size());
    return 0;
}

const Commands kCommands("lithtech",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"rez", "<archive>", "list and read every file in a .REZ archive", cmdRez},
                         });

} // namespace
