// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's commands for the game's MGF archives
// (docs/engines/surfacethunder/formats/mgf.md).

#include "devtools/tool.h"
#include "engines/surfacethunder/formats/mgf.h"

#include "common/text.h"

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace {

using namespace reluva::tool;
using reluva::surfacethunder::MgfArchive;
using reluva::surfacethunder::MgfEntry;

bool matches(const MgfEntry &e, const char *filter) {
    if (!filter)
        return true;
    return reluva::text::toLower(e.name).find(reluva::text::toLower(filter)) != std::string::npos;
}

int cmdList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool surfacethunder mgf-list <file.mgf> [name filter]\n");
        return 2;
    }
    MgfArchive mgf;
    if (reluva::Error err = mgf.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const char *filter = argc > 3 ? argv[3] : nullptr;
    for (const MgfEntry &e : mgf.entries()) {
        if (!matches(e, filter))
            continue;
        const std::time_t t = e.time;
        char when[32] = "";
        if (const std::tm *tm = std::gmtime(&t))
            std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", tm);
        std::printf("%10u  %10u  %s  %s\n", e.offset, e.size, when, e.name.c_str());
    }
    std::printf("%zu files\n", mgf.entries().size());
    return 0;
}

int cmdExtract(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool surfacethunder mgf-extract <file.mgf> <output dir> [name filter]\n");
        return 2;
    }
    MgfArchive mgf;
    if (reluva::Error err = mgf.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const std::filesystem::path out = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    const char *filter = argc > 4 ? argv[4] : nullptr;
    int written = 0;
    for (const MgfEntry &e : mgf.entries()) {
        if (!matches(e, filter))
            continue;
        std::vector<uint8_t> data;
        if (reluva::Error err = mgf.readEntry(e, data)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        std::ofstream file(out / e.name, std::ios::binary);
        if (!file.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()))) {
            std::fprintf(stderr, "couldn't write %s\n", (out / e.name).string().c_str());
            return 1;
        }
        ++written;
    }
    std::printf("%d files written to %s\n", written, out.string().c_str());
    return 0;
}

const Commands kCommands("surfacethunder", {
                                               {"mgf-list", "<file.mgf> [name filter]",
                                                "list an MGF archive's files: offset, size, time and name", cmdList},
                                               {"mgf-extract", "<file.mgf> <output dir> [name filter]",
                                                "write an MGF archive's files to a folder", cmdExtract},
                                           });

} // namespace
