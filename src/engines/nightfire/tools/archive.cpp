// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's James Bond 007: Nightfire commands for its archive,
// bond/assets.007 (docs/engines/nightfire/formats/assets.md): listed,
// extracted, and checked by reading every file in it.

#include "common/fs.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/nightfire/formats/assets.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::nightfire::AssetsArchive;

// The archive itself, or an install's (bond/assets.007), or a bond folder's.
std::optional<std::filesystem::path> findArchive(const char *given) {
    const std::filesystem::path path = given;
    std::error_code ec;
    if (!std::filesystem::is_directory(path, ec))
        return std::filesystem::is_regular_file(path, ec) ? std::optional(path) : std::nullopt;
    if (auto found = reluva::fs::findFile(path, "bond/assets.007"))
        return found;
    return reluva::fs::findFile(path, "assets.007");
}

// Opens the archive `given` names; false, with why on stderr, if it can't.
bool openArchive(const char *given, AssetsArchive &archive) {
    const auto path = findArchive(given);
    if (!path) {
        std::fprintf(stderr, "%s: no assets.007 there, nor in its bond folder\n", given);
        return false;
    }
    if (Error err = archive.open(*path)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    return true;
}

// Each file's unpacked and stored sizes, whether it's compressed (z), and its name.
int cmdArchiveList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool nightfire archive-list <install | assets.007>\n");
        return 2;
    }
    AssetsArchive archive;
    if (!openArchive(argv[2], archive))
        return 1;
    uint64_t total = 0;
    for (const AssetsArchive::Entry &e : archive.entries()) {
        std::printf("%10u %10u %c %s\n", e.size, e.storedSize, e.compressed ? 'z' : ' ', e.name.c_str());
        total += e.size;
    }
    std::printf("%zu files, %llu bytes unpacked\n", archive.entries().size(), static_cast<unsigned long long>(total));
    return 0;
}

int cmdArchiveExtract(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool nightfire archive-extract <install | assets.007> <output folder>\n");
        return 2;
    }
    AssetsArchive archive;
    if (!openArchive(argv[2], archive))
        return 1;
    std::vector<uint8_t> data;
    for (const AssetsArchive::Entry &e : archive.entries()) {
        // The reader refuses names that would leave their folder; this is the tool's own guard.
        const auto out = reluva::fs::pathInside(argv[3], e.name);
        if (!out) {
            std::fprintf(stderr, "%s: not a name to write\n", e.name.c_str());
            return 1;
        }
        if (Error err = archive.read(e, data)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        std::error_code ec;
        std::filesystem::create_directories(out->parent_path(), ec);
        std::ofstream file(*out, std::ios::binary);
        if (!file.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()))) {
            std::fprintf(stderr, "can't write %s\n", out->generic_string().c_str());
            return 1;
        }
    }
    std::printf("%zu files written to %s\n", archive.entries().size(), argv[3]);
    return 0;
}

// Every file read and, if compressed, inflated; then counts by extension
// and a checksum of every file's contents, which name nothing in it.
int cmdArchiveCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool nightfire archive-check <install | assets.007>\n");
        return 2;
    }
    AssetsArchive archive;
    if (!openArchive(argv[2], archive))
        return 1;
    struct Kind {
        uint64_t files = 0;
        uint64_t bytes = 0;
        uint64_t stored = 0;
        uint64_t compressed = 0;
    };
    std::map<std::string, Kind> kinds; // by extension, in lower case
    Kind all;
    reluva::Md5 contents;
    std::vector<uint8_t> data;
    size_t failed = 0;
    for (const AssetsArchive::Entry &e : archive.entries()) {
        if (Error err = archive.read(e, data)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            ++failed;
            continue;
        }
        contents.update(data.data(), data.size());
        std::string extension = reluva::fs::toLower(extensionOf(e.name));
        for (Kind *kind : {&kinds[extension.empty() ? "(none)" : extension.substr(1)], &all}) {
            ++kind->files;
            kind->bytes += e.size;
            kind->stored += e.storedSize;
            kind->compressed += e.compressed;
        }
    }

    std::string digest;
    for (uint8_t b : archive.digest()) {
        char hex[3];
        std::snprintf(hex, sizeof hex, "%02x", b);
        digest += hex;
    }
    std::printf("directory: MD5 %s, as its trailer says; %zu folders, the root's among them, %d deep below it\n",
                digest.c_str(), archive.folders().size(), archive.depth());
    std::printf("%-10s %8s %14s %14s %10s\n", "extension", "files", "bytes", "stored", "compressed");
    const auto row = [](const std::string &name, const Kind &k) {
        std::printf("%-10s %8llu %14llu %14llu %10llu\n", name.c_str(), static_cast<unsigned long long>(k.files),
                    static_cast<unsigned long long>(k.bytes), static_cast<unsigned long long>(k.stored),
                    static_cast<unsigned long long>(k.compressed));
    };
    for (const auto &[name, kind] : kinds)
        row(name, kind);
    row("all", all);
    if (failed) {
        std::fprintf(stderr, "%zu of %zu files can't be read\n", failed, archive.entries().size());
        return 1;
    }
    std::printf("%llu files read, %llu bytes unpacked, %llu compressed; contents MD5 %s\n",
                static_cast<unsigned long long>(all.files), static_cast<unsigned long long>(all.bytes),
                static_cast<unsigned long long>(all.compressed), contents.hexDigest().c_str());
    return 0;
}

const Commands kCommands("nightfire",
                         {
                             {"archive-list", "<install | assets.007>",
                              "list the files in the game's archive, with their sizes", cmdArchiveList},
                             {"archive-extract", "<install | assets.007> <output folder>",
                              "write the files in the game's archive to a folder", cmdArchiveExtract},
                             {"archive-check", "<install | assets.007>",
                              "read every file in the game's archive, and count them by kind", cmdArchiveCheck},
                         });

} // namespace
