// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool archive: what an installer, an archive or a disc image
// holds, as an import reads it (common/install_archive.h), and one of its
// files taken out.

#include "common/install_archive.h"
#include "devtools/tool.h"

#include <cinttypes>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>

namespace {

using namespace reluva::tool;

int cmdArchive(int argc, char **argv) {
    if (argc != 3 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool archive <file or folder> [<name> <output file>]\n");
        return 2;
    }
    std::unique_ptr<reluva::InstallArchive> archive;
    if (reluva::Error err = reluva::openInstallArchive(argv[2], archive)) {
        std::fprintf(stderr, "archive: %s\n", err.message.c_str());
        return 1;
    }
    if (argc == 3) {
        const auto names = archive->list();
        std::printf("%s (%s): %zu files\n", archive->describe().c_str(), archive->kind(), names.size());
        for (const std::string &name : names)
            std::printf("%12" PRIu64 "  %s\n", archive->size(name).value_or(0), name.c_str());
        return 0;
    }
    std::ofstream out(argv[4], std::ios::binary | std::ios::trunc);
    if (!out) {
        std::fprintf(stderr, "archive: can't write %s\n", argv[4]);
        return 1;
    }
    if (reluva::Error err = archive->copyTo(argv[3], out)) {
        std::fprintf(stderr, "archive: %s\n", err.message.c_str());
        return 1;
    }
    return 0;
}

const Commands kCommands("", {
                                 {"archive", "<file or folder> [<name> <output file>]",
                                  "list an installer's, an archive's or a disc image's files as an import reads "
                                  "them, or take one out",
                                  cmdArchive},
                             });

} // namespace
