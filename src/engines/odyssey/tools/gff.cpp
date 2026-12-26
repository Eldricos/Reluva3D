// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for GFF files: one dumped as text, and
// every one in some folders read and written back.

#include "devtools/tool.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/text.h"
#include "engines/odyssey/tools/checks.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::odyssey::GFF;
using reluva::odyssey::GFFType;
using reluva::odyssey::tools::GFFCheck;

// A GFF file's tree, as text.
int cmdGFF(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey gff <file>\n");
        return 2;
    }
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    GFF gff;
    if (Error e = gff.read(data)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    std::fputs(reluva::odyssey::gffText(gff).c_str(), stdout);
    return 0;
}

// Every GFF file under some folders, found by its signature: read, written,
// read again and compared.
int cmdGFFCheck(int argc, char **argv) {
    bool listDiffering = false;
    std::vector<std::filesystem::path> folders;
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "--differing") == 0)
            listDiffering = true;
        else
            folders.emplace_back(argv[i]);
    }
    if (folders.empty()) {
        std::fprintf(stderr, "usage: reluva-tool odyssey gff-check [--differing] <folder>...\n");
        return 2;
    }

    std::vector<std::filesystem::path> files;
    for (const std::filesystem::path &folder : folders) {
        std::error_code ec;
        for (const auto &entry : std::filesystem::recursive_directory_iterator(folder, ec))
            if (entry.is_regular_file())
                files.push_back(entry.path());
        if (ec) {
            std::fprintf(stderr, "%s: %s\n", folder.string().c_str(), ec.message().c_str());
            return 1;
        }
    }
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a < b; });

    GFFCheck check;
    size_t others = 0;
    for (const std::filesystem::path &path : files) {
        uint8_t signature[8];
        {
            std::ifstream in(path, std::ios::binary);
            if (!in.read(reinterpret_cast<char *>(signature), sizeof(signature)) ||
                !reluva::odyssey::isGFF(signature, sizeof(signature))) {
                ++others;
                continue;
            }
        }
        const std::string name = path.generic_string();
        Bytes original;
        if (!readFile(name.c_str(), original)) {
            check.fail(name + ": can't be read");
            continue;
        }
        check.check(name, original);
        if (listDiffering && check.differing())
            std::printf("differs in %s: %s\n", check.differing(), name.c_str());
    }

    GFFCheck::Count all;
    std::printf("kind  files  written the same\n");
    for (const auto &[kind, count] : check.byKind()) {
        std::printf("%s %6zu %6zu\n", kind.c_str(), count.files, count.same);
        all.files += count.files;
        all.same += count.same;
    }
    const reluva::odyssey::tools::GFFTotals &totals = check.totals();
    std::printf("all  %6zu %6zu\n", all.files, all.same);
    std::printf("%zu structs, %zu fields; structs nest %d below the root, lists hold up to %zu\n", totals.structs,
                totals.fields, totals.deepest, totals.longestList);
    std::printf("fields by type:");
    for (uint32_t type = 0; type <= reluva::odyssey::kGFFLastType; ++type)
        std::printf("%s %s %zu", type ? "," : "", reluva::odyssey::gffTypeName(GFFType(type)), totals.byType[type]);
    std::printf("\n");
    for (const auto &[section, count] : check.differFirstIn())
        std::printf("differing first in the %s: %zu\n", section.c_str(), count);
    const std::vector<std::string> &failures = check.failures();
    std::printf("%zu other files passed over, %zu failures\n", others, failures.size());
    for (const std::string &failure : failures)
        std::printf("  %s\n", failure.c_str());
    return failures.empty() ? 0 : 1;
}

const Commands kCommands("odyssey",
                         {
                             {"gff", "<file>",
                              "dump a GFF file's tree: each field's label, type and value, a localised string's "
                              "strings with their language ids, void data as its size and MD5",
                              cmdGFF},
                             {"gff-check", "[--differing] <folder>...",
                              "read every GFF file in the folders, by its signature, write each back and read it "
                              "again; count them by kind and those written byte for byte as they were, list every "
                              "failure (--differing: and each file written otherwise)",
                              cmdGFFCheck},
                         });

} // namespace
