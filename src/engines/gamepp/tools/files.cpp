// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Game++ commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "common/md5.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/gamepp/formats/rpk.h"
#include "engines/gamepp/import.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::ImportPlan;
using reluva::gamepp::RpkArchive;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool gamepp files <game folder>\n");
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

bool openArchive(RpkArchive &rpk, const char *path) {
    const Error err = rpk.open(path);
    if (err)
        std::fprintf(stderr, "%s: %s\n", path, err.message.c_str());
    return !err;
}

// An archive's directory; or every file in it read, and a checksum of
// each kind's names and contents.
int cmdRpk(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool gamepp rpk <archive.rpk> [-check]\n");
        return 2;
    }
    RpkArchive rpk;
    if (!openArchive(rpk, argv[2]))
        return 1;
    const bool check = argc > 3 && std::strcmp(argv[3], "-check") == 0;
    struct Kind {
        size_t files = 0;
        uint64_t bytes = 0;
        reluva::Md5 md5;
    };
    std::map<std::string, Kind> kinds;
    uint64_t total = 0;
    int failed = 0;
    std::vector<uint8_t> data;
    for (const RpkArchive::Entry &e : rpk.entries()) {
        total += e.size;
        if (!check) {
            std::printf("%10u %10u  %s\n", e.offset, e.size, e.name.c_str());
            continue;
        }
        if (Error err = rpk.read(e.name, data)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            ++failed;
            continue;
        }
        Kind &kind = kinds[reluva::text::toLower(extensionOf(e.name))];
        ++kind.files;
        kind.bytes += data.size();
        kind.md5.update(e.name.data(), e.name.size());
        kind.md5.update(data.data(), data.size());
    }
    for (auto &[extension, kind] : kinds)
        std::printf("%-5s %5zu files %10llu bytes  %s\n", extension.c_str(), kind.files,
                    static_cast<unsigned long long>(kind.bytes), kind.md5.hexDigest().c_str());
    std::printf("%s: %zu files in %zu folders, %llu bytes%s\n", rpk.describe().c_str(), rpk.entries().size(),
                rpk.folders(), static_cast<unsigned long long>(total),
                failed ? reluva::text::format(", %d not read", failed).c_str() : "");
    return failed ? 1 : 0;
}

int cmdExtract(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool gamepp extract <archive.rpk> <output folder> [pattern]\n"
                             "  e.g. extract forcecommand.rpk out '*.bmp'\n");
        return 2;
    }
    RpkArchive rpk;
    if (!openArchive(rpk, argv[2]))
        return 1;
    const std::string pattern = argc > 4 ? argv[4] : "*";
    int extracted = 0;
    int failed = 0;
    std::vector<uint8_t> data;
    for (const RpkArchive::Entry &e : rpk.entries()) {
        if (!reluva::text::matchGlob(e.name, pattern))
            continue;
        // No way out of the folder, on any system.
        if (e.name.find("..") != std::string::npos || e.name.find_first_of(":\\") != std::string::npos ||
            e.name[0] == '/') {
            std::fprintf(stderr, "skipped %s\n", e.name.c_str());
            ++failed;
            continue;
        }
        const std::filesystem::path target = std::filesystem::path(argv[3]) / e.name;
        std::error_code ec;
        std::filesystem::create_directories(target.parent_path(), ec);
        if (rpk.read(e.name, data) || !reluva::writeFile(target, data)) {
            std::fprintf(stderr, "could not extract %s\n", e.name.c_str());
            ++failed;
            continue;
        }
        ++extracted;
    }
    std::printf("Extracted %d files%s\n", extracted, failed ? reluva::text::format(", %d failed", failed).c_str() : "");
    return failed ? 1 : 0;
}

// What Import Game would copy from the CDs, copies or images given, and
// with -to, the import itself.
int cmdImport(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool gamepp import <CD, image or install>... [-to <new folder>]\n");
        return 2;
    }
    std::vector<ImportPlan> plans;
    std::filesystem::path to;
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "-to") == 0 && i + 1 < argc) {
            to = argv[++i];
            continue;
        }
        std::string message;
        if (plans.empty())
            plans = reluva::gamepp::planImport("gamepp", argv[i]);
        else if (!reluva::gamepp::addToImport(plans.front(), argv[i], message)) {
            std::fprintf(stderr, "%s: %s\n", argv[i], message.c_str());
            return 1;
        }
        if (plans.empty()) {
            std::fprintf(stderr, "%s: nothing of the game there\n", argv[i]);
            return 1;
        }
    }
    if (plans.empty()) {
        std::fprintf(stderr, "no CD, image or install given\n");
        return 2;
    }
    const ImportPlan &plan = plans.front();
    for (const ImportPlan::File &f : plan.files)
        std::printf("%12llu  %s\n", static_cast<unsigned long long>(f.size), f.to.c_str());
    std::printf("%s: %zu files, %llu bytes\n", plan.game.description.c_str(), plan.files.size(),
                static_cast<unsigned long long>(plan.totalBytes()));
    for (const std::string &note : plan.notes)
        std::printf("note: %s\n", note.c_str());
    if (!plan.incomplete.empty())
        std::printf("incomplete: %s\n", plan.incomplete.c_str());
    if (to.empty())
        return 0;
    std::error_code ec;
    if (!plan.incomplete.empty() || (std::filesystem::exists(to, ec) && !std::filesystem::is_empty(to, ec))) {
        std::fprintf(stderr, "not imported: %s\n",
                     plan.incomplete.empty() ? "the folder isn't empty" : "it isn't complete");
        return 1;
    }
    if (Error err = reluva::runImport(plan, to, nullptr)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("imported\n");
    return 0;
}

const Commands kCommands(
    "gamepp",
    {
        {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
        {"rpk", "<archive.rpk> [-check]",
         "an archive's directory: offsets, sizes and names; -check reads every file instead", cmdRpk},
        {"extract", "<archive.rpk> <output folder> [pattern]", "files taken out of an archive", cmdExtract},
        {"import", "<CD, image or install>... [-to <new folder>]",
         "what Import Game copies from the CDs, their copies or images, or an install; -to copies it", cmdImport},
    });

} // namespace
