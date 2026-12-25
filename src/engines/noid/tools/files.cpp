// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Avoid the Noid commands for the game's files.

#include "common/fs.h"
#include "common/stream.h"
#include "common/zip.h"
#include "devtools/tool.h"
#include "engines/noid/formats/packed.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::noid;

// What a file holds: itself unpacked, or a bank's parts, or nothing if it isn't packed.
Error contents(const std::string &name, const std::vector<uint8_t> &bytes, std::vector<std::vector<uint8_t>> &out) {
    out.clear();
    if (fs::normalizeDosPath(name) == fs::normalizeDosPath("MDIDF.BIN"))
        return unpackBank(bytes, out);
    PackedHeader header;
    if (!readPackedHeader(bytes, header))
        return Error::success();
    return unpack(bytes, out.emplace_back());
}

// The files in a folder, by name; false, with a message, if it can't be read.
bool filesIn(const char *folder, std::vector<std::filesystem::path> &files) {
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec))
        if (entry.is_regular_file())
            files.push_back(entry.path());
    if (ec)
        std::fprintf(stderr, "%s: %s\n", folder, ec.message().c_str());
    std::ranges::sort(files);
    return !ec;
}

int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool noid files <game folder>\n");
        return 2;
    }
    std::vector<std::filesystem::path> files;
    if (!filesIn(argv[2], files))
        return 1;
    int damaged = 0;
    for (const auto &file : files) {
        const std::string name = file.filename().string();
        std::vector<uint8_t> bytes;
        std::vector<std::vector<uint8_t>> parts;
        const Error e = readFile(file, bytes) ? contents(name, bytes, parts) : Error::fail("can't be read");
        std::printf("%-12s %7zu", name.c_str(), bytes.size());
        for (const auto &part : e ? std::vector<std::vector<uint8_t>>{} : parts)
            std::printf("  %zu (%08x)", part.size(), crc32(part.data(), part.size()));
        std::printf("%s%s\n", e ? "  " : "", e.message.c_str());
        damaged += e ? 1 : 0;
    }
    std::printf("%zu files, %d damaged\n", files.size(), damaged);
    return damaged ? 1 : 0;
}

int cmdUnpack(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool noid unpack <game folder> <output folder>\n");
        return 2;
    }
    std::vector<std::filesystem::path> files;
    if (!filesIn(argv[2], files))
        return 1;
    std::error_code ec;
    std::filesystem::create_directories(argv[3], ec);
    int failed = 0;
    for (const auto &file : files) {
        const std::string name = file.filename().string();
        std::vector<uint8_t> bytes;
        std::vector<std::vector<uint8_t>> parts;
        const Error e = readFile(file, bytes) ? contents(name, bytes, parts) : Error::fail("can't be read");
        if (e) {
            std::fprintf(stderr, "%s: %s\n", name.c_str(), e.message.c_str());
            ++failed;
            continue;
        }
        for (size_t i = 0; i < parts.size(); ++i) {
            const std::string to = parts.size() == 1 ? name : name + "." + std::to_string(i);
            if (!writeFile(std::filesystem::path(argv[3]) / to, parts[i])) {
                std::fprintf(stderr, "%s: can't be written\n", to.c_str());
                ++failed;
            }
        }
    }
    return failed ? 1 : 0;
}

const tool::Commands kCommands(
    "noid",
    {
        {"files", "<game folder>", "list the files, with the size and CRC-32 of what each packed one holds", cmdFiles},
        {"unpack", "<game folder> <output folder>", "unpack each packed file, and each part of the music's", cmdUnpack},
    });

} // namespace
