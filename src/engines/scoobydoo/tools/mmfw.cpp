// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo commands for MMFW resource files
// (docs/engines/scoobydoo/games/jinx/formats/mmfw.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/formats/mmfw.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::scoobydoo;
using namespace reluva::tool;

bool openFile(const char *path, ResourceFile &file) {
    if (Error e = file.open(path)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    return true;
}

std::string macTimeText(uint32_t mac) {
    if (mac == 0)
        return "-";
    const std::time_t t = std::time_t(macToUnixTime(mac));
    char text[32];
    std::strftime(text, sizeof text, "%Y-%m-%d %H:%M:%S", std::gmtime(&t));
    return text;
}

// The header, and every entry: its offset, size, time and name.
int cmdList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmfw-list <file>\n");
        return 2;
    }
    ResourceFile file;
    if (!openFile(argv[2], file))
        return 1;
    std::printf("%s, %s, version %u, checksum %08x, fields %u %08x %08x, %zu entries, its table at 0x%x\n",
                resourceTag(file.kind()), file.bigEndian() ? "big-endian" : "little-endian", file.version(),
                file.storedChecksum(), file.field18(), file.field1a(), file.field1e(), file.entries().size(),
                file.tableOffset());
    for (size_t i = 0; i < file.entries().size(); i++) {
        const ResourceEntry &e = file.entries()[i];
        std::printf("%5zu  %10u %9u  %s  %s\n", i, e.offset, e.size, macTimeText(e.modified).c_str(), e.name.c_str());
    }
    return 0;
}

// Each entry's bytes, as a file named after it (or its number).
int cmdExtract(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmfw-extract <file> <output folder> [entry...]\n");
        return 2;
    }
    ResourceFile file;
    if (!openFile(argv[2], file))
        return 1;
    const std::filesystem::path out = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    std::vector<size_t> which;
    for (int a = 4; a < argc; a++) {
        const int byName = file.find(argv[a]);
        which.push_back(byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[a], nullptr, 10)));
    }
    if (which.empty())
        for (size_t i = 0; i < file.entries().size(); i++)
            which.push_back(i);
    for (size_t i : which) {
        std::vector<uint8_t> data;
        if (Error e = file.read(i, data)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }
        const std::string &name = file.entries()[i].name;
        const std::filesystem::path path = out / (name.empty() ? std::to_string(i) + ".bin" : name);
        if (!writeFile(path, data)) {
            std::fprintf(stderr, "can't write %s\n", path.string().c_str());
            return 1;
        }
    }
    std::printf("%zu entries to %s\n", which.size(), out.string().c_str());
    return 0;
}

// Whether the file's checksum is what its header says, as the program checks it.
int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmfw-check <file>...\n");
        return 2;
    }
    int bad = 0;
    for (int a = 2; a < argc; a++) {
        ResourceFile file;
        if (!openFile(argv[a], file)) {
            bad++;
            continue;
        }
        uint32_t crc = 0;
        if (Error e = file.checksum(crc)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            bad++;
            continue;
        }
        const bool ok = crc == file.storedChecksum();
        bad += ok ? 0 : 1;
        std::printf("%s: %s (%08x, header %08x)\n", argv[a], ok ? "ok" : "bad checksum", crc, file.storedChecksum());
    }
    return bad ? 1 : 0;
}

const Commands kCommands("scoobydoo",
                         {
                             {"mmfw-list", "<file>", "an MMFW resource file's header and entries", cmdList},
                             {"mmfw-extract", "<file> <output folder> [entry...]",
                              "an MMFW resource file's entries as files, all or those named (or numbered)", cmdExtract},
                             {"mmfw-check", "<file>...", "whether MMFW resource files' checksums are right", cmdCheck},
                         });

} // namespace
