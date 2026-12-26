// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's shared commands for DOS programs: reading 32-bit ones, and
// counting a library's by what they are.

#include "devtools/tool.h"

#include "common/dos_program.h"
#include "common/le.h"
#include "common/text.h"

#include <algorithm>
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

std::string objectFlags(const reluva::LeImage::Object &o) {
    std::string s;
    s += o.isReadable() ? 'r' : '-';
    s += o.isWritable() ? 'w' : '-';
    s += o.isCode() ? 'x' : '-';
    s += o.is32Bit() ? " 32-bit" : " 16-bit";
    if (o.flags & 0x100)
        s += " zero-filled";
    return s;
}

const char *sourceName(uint8_t source) {
    switch (source) {
    case reluva::LeFixup::kByte:
        return "byte";
    case reluva::LeFixup::kSelector:
        return "16-bit selector";
    case reluva::LeFixup::kPointer16:
        return "16:16 pointer";
    case reluva::LeFixup::kOffset16:
        return "16-bit offset";
    case reluva::LeFixup::kPointer32:
        return "16:32 pointer";
    case reluva::LeFixup::kOffset32:
        return "32-bit offset";
    case reluva::LeFixup::kRelative32:
        return "32-bit self-relative";
    default:
        return "unknown";
    }
}

// An LE or LX program's header, objects, start and fixups, as reluva::parseLe reads them.
int cmdLeInfo(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool le-info <file>\n");
        return 2;
    }
    Bytes d;
    if (!readFile(argv[2], d))
        return 1;
    reluva::LeImage le;
    if (reluva::Error err = reluva::parseLe(d, le)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    std::printf("%s \"%s\", MZ stub at 0x%x, header at 0x%x; CPU %u (1 286, 2 386, 3 486), system %u (1 OS/2, 2 "
                "Windows, 3 DOS 4, 4 Windows 386)\n",
                le.lx ? "LX" : "LE", le.name.c_str(), le.stub, le.header, le.cpu, le.system);
    std::printf("module flags 0x%08x, version %u; %zu pages of 0x%x bytes, %s %u; data pages at 0x%x\n", le.moduleFlags,
                le.moduleVersion, le.pages.size(), le.pageSize, le.lx ? "shift" : "the last", le.lastPageOrShift,
                le.dataPages);
    if (!le.description.empty())
        std::printf("description \"%s\"\n", le.description.c_str());
    std::printf("starts at %u:0x%x (0x%08x), stack at %u:0x%x (0x%08x)\n", le.eipObject, le.eip,
                le.address(le.eipObject, le.eip), le.espObject, le.esp, le.address(le.espObject, le.esp));

    std::printf("\nobjects:\n");
    for (size_t i = 0; i < le.objects.size(); ++i) {
        const auto &o = le.objects[i];
        std::printf("  %2zu at 0x%08x, 0x%08x bytes, flags 0x%04x (%s), pages %u+%u\n", i + 1, o.base, o.size, o.flags,
                    objectFlags(o).c_str(), o.firstPage, o.pageCount);
    }
    std::map<uint16_t, size_t> pageKinds;
    for (const auto &p : le.pages)
        pageKinds[p.kind]++;
    std::printf("pages by kind (0 stored, 1 iterated, 2 invalid, 3 zero-filled, 4 range, 5 compressed):");
    for (const auto &[kind, n] : pageKinds)
        std::printf(" %u: %zu", kind, n);

    std::printf("\n\n%zu entries, %zu resident and %zu non-resident names, %zu modules imported\n", le.entries.size(),
                le.residentNames.size(), le.nonResidentNames.size(), le.importNames.size());
    std::vector<reluva::LeFixup> fixups;
    if (reluva::Error err = reluva::readLeFixups(d, le, fixups)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    static const char *const kTargets[] = {"internal", "import by ordinal", "import by name", "entry"};
    std::map<std::pair<int, int>, size_t> counts;
    for (const reluva::LeFixup &f : fixups)
        counts[{f.target(), f.source()}]++;
    std::printf("%zu fixups:\n", fixups.size());
    for (const auto &[kind, n] : counts)
        std::printf("  %-18s %-21s %zu\n", kTargets[kind.first], sourceName(uint8_t(kind.second)), n);
    return 0;
}

// Each program's class, counted, for a player's library: files given, and
// in folders given the .EXE, .COM and .EXP files at any depth.
int cmdDosClassify(int argc, char **argv) {
    std::vector<std::filesystem::path> files;
    bool list = false;
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "-list") == 0) {
            list = true;
            continue;
        }
        const std::filesystem::path path = argv[i];
        std::error_code ec;
        if (!std::filesystem::is_directory(path, ec)) {
            files.push_back(path);
            continue;
        }
        const auto options = std::filesystem::directory_options::skip_permission_denied;
        for (auto it = std::filesystem::recursive_directory_iterator(path, options, ec);
             !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            const std::string ext = reluva::text::toUpper(it->path().extension().string());
            if ((ext == ".EXE" || ext == ".COM" || ext == ".EXP") && it->is_regular_file(ec))
                files.push_back(it->path());
        }
    }
    if (files.empty()) {
        std::fprintf(stderr, "usage: reluva-tool dos-classify <file or folder>... [-list]\n");
        return 2;
    }
    // Folders' files in the same order on every system.
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a < b; });

    std::map<std::string, size_t> counts;
    size_t read = 0;
    for (const std::filesystem::path &path : files) {
        Bytes d;
        if (!readFile(path.string().c_str(), d))
            continue;
        ++read;
        const std::string what = reluva::classifyDosProgram(d, path.filename().string()).describe();
        counts[what]++;
        if (list)
            std::printf("%-40s %s\n", what.c_str(), path.generic_string().c_str());
    }
    std::vector<std::pair<std::string, size_t>> sorted(counts.begin(), counts.end());
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    if (list)
        std::printf("\n");
    for (const auto &[what, n] : sorted)
        std::printf("%6zu  %s\n", n, what.c_str());
    std::printf("%6zu  files\n", read);
    return 0;
}

const Commands kCommands("", {
                                 {"le-info", "<file>",
                                  "a 32-bit LE or LX program's header, objects, start and the fixups of each kind "
                                  "(DOS/4GW's and other DOS extenders' programs, bound to the extender or not)",
                                  cmdLeInfo},
                                 {"dos-classify", "<file or folder>... [-list]",
                                  "count DOS programs by class: real mode or which format, the DOS extender and the "
                                  "packer, as their marks tell; folders' .EXE, .COM and .EXP files at any depth; "
                                  "-list gives each file's class too",
                                  cmdDosClassify},
                             });

} // namespace
