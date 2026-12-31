// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's shared command for looking into games' installers
// (common/nsis.h).

#include "common/fs.h"
#include "common/nsis.h"
#include "common/stream.h"
#include "devtools/tool.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;

int cmdNsis(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool nsis <setup.exe> [output folder]\n");
        return 2;
    }
    reluva::NSISInstaller installer;
    reluva::Error e = installer.open(argv[2]);
    if (!e)
        e = installer.verify();
    if (e) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    for (const reluva::NSISFile &file : installer.files()) {
        if (argc < 4) {
            std::printf("%10u  %-6s  %s\n", file.packedSize, file.packed ? "packed" : "", file.path.c_str());
            continue;
        }
        const auto to = reluva::fs::pathInside(argv[3], file.path);
        if (!to) {
            std::fprintf(stderr, "%s is outside the folder\n", file.path.c_str());
            return 1;
        }
        Bytes bytes;
        if (const reluva::Error failed = installer.extract(file, bytes)) {
            std::fprintf(stderr, "%s\n", failed.message.c_str());
            return 1;
        }
        std::error_code ignored; // the write fails if the folder wasn't made
        std::filesystem::create_directories(to->parent_path(), ignored);
        if (!reluva::writeFile(*to, bytes)) {
            std::fprintf(stderr, "can't write %s\n", to->string().c_str());
            return 1;
        }
    }
    std::printf("%zu files\n", installer.files().size());
    return 0;
}

const Commands kCommands("", {
                                 {"nsis", "<setup.exe> [output folder]",
                                  "list the program's files in an NSIS installer, or unpack them to a folder", cmdNsis},
                             });

} // namespace
