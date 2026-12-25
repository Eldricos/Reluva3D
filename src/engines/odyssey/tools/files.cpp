// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "devtools/tool.h"
#include "engines/odyssey/kotor/detection.h"

#include <cstdio>
#include <filesystem>
#include <system_error>

namespace {

using namespace reluva;
using namespace reluva::tool;
namespace kotor = reluva::odyssey::kotor;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey files <game folder>\n");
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

// Verify Game Files as the launcher runs it: what's missing or damaged, or
// that the install is whole.
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey verify <game folder>\n");
        return 2;
    }
    if (Error err = kotor::verifyGameFiles(argv[2])) {
        std::printf("%s\n", err.message.c_str());
        return 1;
    }
    std::printf("every file the game needs is there and whole\n");
    return 0;
}

const Commands kCommands("odyssey",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"verify", "<game folder>",
                              "check every file Knights of the Old Republic needs, as Verify Game Files does",
                              cmdVerify},
                         });

} // namespace
