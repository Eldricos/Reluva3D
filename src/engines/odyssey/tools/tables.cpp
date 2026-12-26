// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for the 2DA tables and the talk table.

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/formats/text.h"
#include "engines/odyssey/tools/checks.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::odyssey::TalkTable;
using reluva::odyssey::TwoDA;
using reluva::odyssey::tools::TableCounts;

// A table as text, tab-separated: the column labels, then each row's label
// and cells.
int cmd2DA(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey 2da <file>\n");
        return 2;
    }
    TwoDA table;
    if (Error err = table.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::fputs(reluva::odyssey::twoDAText(table).c_str(), stdout);
    return 0;
}

void printEntry(const std::string &strref, const TalkTable::Entry &e) {
    std::fputs(reluva::odyssey::talkEntryText(strref, e).c_str(), stdout);
}

// A talk table's strings, given or all: each one's reference, flags, sound,
// sound length and text, as stored, and whether the game finds those given.
int cmdTLK(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey tlk <dialog.tlk> [strref...]\n");
        return 2;
    }
    TalkTable tlk;
    if (Error err = tlk.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (argc == 3) {
        std::printf("language %u, %u strings\n", tlk.language(), tlk.size());
        for (uint32_t i = 0; i < tlk.size(); ++i)
            printEntry(std::to_string(i), tlk.entry(i));
        return 0;
    }
    for (int i = 3; i < argc; ++i) {
        // parseNumber gives 0 for what isn't a number, which is a string's
        // reference too.
        char *end = nullptr;
        const long long number = std::strtoll(argv[i], &end, 0);
        if (end == argv[i] || *end || number < -1 || number > 0xffffffffLL) {
            std::fprintf(stderr, "%s: not a string reference (0 to 0xffffffff, or -1 for none)\n", argv[i]);
            return 2;
        }
        const uint32_t strref = uint32_t(number);
        // By its low 24 bits, as the game takes one (0x41dea9).
        const uint32_t index = strref & 0x00ffffff;
        std::string label = std::to_string(strref);
        if (index != strref && strref != reluva::odyssey::kNoStrRef)
            label += " (" + std::to_string(index) + ")";
        if (strref == reluva::odyssey::kNoStrRef) {
            std::printf("%s\tthe reference for none: empty\n", label.c_str());
        } else if (index >= tlk.size()) {
            std::printf("%s\tpast the end of %u strings: the game finds none\n", label.c_str(), tlk.size());
        } else {
            printEntry(label, tlk.entry(index));
            if (!tlk.fetch(strref).found)
                std::printf("\tflagged 0x8000: the game finds none\n");
        }
    }
    return 0;
}

void countTable(const std::filesystem::path &path, TableCounts &c) {
    TwoDA t;
    if (Error err = t.open(path)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        ++c.failed;
        return;
    }
    c.add(t, reluva::text::toLower(path.stem().string()));
}

// A talk table's counts, to compare with docs/engines/odyssey/games/kotor/formats/tlk.md.
bool checkTalkTable(const std::filesystem::path &path) {
    TalkTable tlk;
    if (Error err = tlk.open(path)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    reluva::odyssey::tools::TalkTableCounts(tlk).print(path.filename().string(), tlk.language());
    return true;
}

// Every .2da in the folders given, and each .2da or .tlk file given: what
// they hold, to compare with the pages' counts.
int cmdTablesCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey tables-check <folder or file>...\n");
        return 2;
    }
    std::vector<std::filesystem::path> tables;
    std::vector<std::filesystem::path> talkTables;
    int failed = 0;
    for (int i = 2; i < argc; ++i) {
        const std::filesystem::path arg = argv[i];
        std::error_code ec;
        if (std::filesystem::is_directory(arg, ec)) {
            for (const auto &entry : std::filesystem::recursive_directory_iterator(arg, ec))
                if (entry.is_regular_file() &&
                    reluva::text::equalsIgnoreCase(entry.path().extension().string(), ".2da"))
                    tables.push_back(entry.path());
            if (ec) {
                std::fprintf(stderr, "%s: %s\n", argv[i], ec.message().c_str());
                ++failed;
            }
        } else if (reluva::text::equalsIgnoreCase(arg.extension().string(), ".tlk")) {
            talkTables.push_back(arg);
        } else if (reluva::text::equalsIgnoreCase(arg.extension().string(), ".2da")) {
            tables.push_back(arg);
        } else {
            std::fprintf(stderr, "%s: neither a folder, a .2da nor a .tlk\n", argv[i]);
            ++failed;
        }
    }
    std::stable_sort(tables.begin(), tables.end(), [](const std::filesystem::path &a, const std::filesystem::path &b) {
        return a.generic_string() < b.generic_string();
    });

    TableCounts c;
    for (const std::filesystem::path &path : tables)
        countTable(path, c);
    if (!tables.empty())
        c.print();
    failed += c.failed;
    for (const std::filesystem::path &path : talkTables)
        failed += !checkTalkTable(path);
    return failed ? 1 : 0;
}

const Commands kCommands("odyssey",
                         {
                             {"2da", "<file>", "print a 2DA table as text: tab-separated, row labels first", cmd2DA},
                             {"tlk", "<dialog.tlk> [strref...]",
                              "print a talk table's strings, those given or all: flags, sound, length, text", cmdTLK},
                             {"tables-check", "<folder or file>...",
                              "read every .2da in the folders and each .2da or .tlk given, and print their counts",
                              cmdTablesCheck},
                         });

} // namespace
