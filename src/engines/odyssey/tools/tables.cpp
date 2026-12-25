// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey commands for the 2DA tables and the talk table.

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/two_da.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::odyssey::TalkTable;
using reluva::odyssey::TwoDA;

// A cell or a string on one line: its tabs, line ends and backslashes escaped.
std::string escaped(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\\')
            out += "\\\\";
        else if (c == '\t')
            out += "\\t";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else
            out += c;
    }
    return out;
}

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
    for (const std::string &column : table.columns())
        std::printf("\t%s", escaped(column).c_str());
    std::printf("\n");
    for (size_t row = 0; row < table.rows(); ++row) {
        std::printf("%s", escaped(table.rowLabel(row)).c_str());
        for (size_t column = 0; column < table.columns().size(); ++column)
            std::printf("\t%s", escaped(table.cell(row, column)).c_str());
        std::printf("\n");
    }
    return 0;
}

void printEntry(const std::string &strref, const TalkTable::Entry &e) {
    std::printf("%s\t0x%x\t%s\t%g\t%s\n", strref.c_str(), e.flags, e.sound.c_str(), double(e.soundLength),
                escaped(e.text).c_str());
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
        // By its low 24 bits, as the game takes one.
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

struct TableCounts {
    int tables = 0;
    int binary = 0;
    int partedByNuls = 0;
    int numberedRows = 0;    // labelled 0 to one less than their count
    int stringsMismatch = 0; // the strings' field isn't the bytes after it
    int withDefault = 0;
    int failed = 0;
    uint64_t rows = 0;
    uint64_t columns = 0;
    uint64_t cells = 0;
    uint64_t emptyCells = 0;
    std::set<std::string> names;
    std::set<std::string> numberedNames;
    size_t mostRows = 0;
    size_t mostColumns = 0;
    size_t mostStrings = 0;
    std::string mostRowsName;
    std::string mostColumnsName;
    std::string mostStringsName;
};

void countTable(const std::filesystem::path &path, TableCounts &c) {
    TwoDA t;
    if (Error err = t.open(path)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        ++c.failed;
        return;
    }
    const std::string name = reluva::text::toLower(path.stem().string());
    ++c.tables;
    c.names.insert(name);
    c.binary += t.binary();
    c.partedByNuls += t.partedByNuls();
    c.stringsMismatch += t.binary() && t.stringsField() != t.stringsBytes();
    c.rows += t.rows();
    c.columns += t.columns().size();
    bool numbered = true;
    for (size_t row = 0; row < t.rows(); ++row) {
        numbered = numbered && t.rowLabel(row) == std::to_string(row);
        for (size_t column = 0; column < t.columns().size(); ++column) {
            ++c.cells;
            c.emptyCells += t.cell(row, column).empty();
        }
    }
    c.numberedRows += numbered;
    if (numbered)
        c.numberedNames.insert(name);
    c.withDefault += !t.defaultValue().empty();
    if (t.rows() > c.mostRows) {
        c.mostRows = t.rows();
        c.mostRowsName = name;
    }
    if (t.columns().size() > c.mostColumns) {
        c.mostColumns = t.columns().size();
        c.mostColumnsName = name;
    }
    if (t.stringsBytes() > c.mostStrings) {
        c.mostStrings = t.stringsBytes();
        c.mostStringsName = name;
    }
}

struct FlagCounts {
    int strings = 0;
    int withText = 0;
    int withSound = 0;
};

// A talk table's counts, to compare with docs/engines/odyssey/games/kotor/formats/tlk.md.
bool checkTalkTable(const std::filesystem::path &path) {
    TalkTable tlk;
    if (Error err = tlk.open(path)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    std::map<uint32_t, FlagCounts> byFlags;
    int withText = 0;
    int withSound = 0;
    int soundLengths = 0;
    int variances = 0;
    int found = 0;
    uint64_t textBytes = 0;
    uint64_t lineFeeds = 0;
    uint64_t high = 0;
    std::set<std::string> sounds;
    for (uint32_t i = 0; i < tlk.size(); ++i) {
        const TalkTable::Entry e = tlk.entry(i);
        FlagCounts &f = byFlags[e.flags];
        ++f.strings;
        if (!e.text.empty()) {
            ++withText;
            ++f.withText;
        }
        if (!e.sound.empty()) {
            ++withSound;
            ++f.withSound;
            sounds.insert(reluva::text::toLower(e.sound));
        }
        soundLengths += e.soundLength != 0.0f;
        variances += e.volumeVariance != 0 || e.pitchVariance != 0;
        found += tlk.fetch(i).found;
        textBytes += e.text.size();
        for (char ch : e.text) {
            lineFeeds += ch == '\n';
            high += uint8_t(ch) > 0x7f;
        }
    }
    std::printf("%s: language %u; strings %u, with text %d, with a sound %d (%zu names), found %d\n",
                path.filename().string().c_str(), tlk.language(), tlk.size(), withText, withSound, sounds.size(),
                found);
    std::printf("  text: %llu bytes, %llu line feeds, %llu above 0x7f; sound lengths not 0: %d; variances not 0: %d\n",
                static_cast<unsigned long long>(textBytes), static_cast<unsigned long long>(lineFeeds),
                static_cast<unsigned long long>(high), soundLengths, variances);
    for (const auto &[flags, f] : byFlags)
        std::printf("  flags 0x%x: %d strings, %d with text, %d with a sound\n", flags, f.strings, f.withText,
                    f.withSound);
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
    if (!tables.empty()) {
        std::printf("tables: %d of %zu names (%d binary, %d text; %d parted by NULs); %d failed\n", c.tables,
                    c.names.size(), c.binary, c.tables - c.binary, c.partedByNuls, c.failed);
        std::printf("  rows %llu, columns %llu, cells %llu, empty cells %llu\n",
                    static_cast<unsigned long long>(c.rows), static_cast<unsigned long long>(c.columns),
                    static_cast<unsigned long long>(c.cells), static_cast<unsigned long long>(c.emptyCells));
        std::printf("  rows labelled 0 to n-1: %d (%zu names); strings' size field not their bytes: %d; with a "
                    "default: %d\n",
                    c.numberedRows, c.numberedNames.size(), c.stringsMismatch, c.withDefault);
        std::printf("  most rows: %s %zu; most columns: %s %zu\n", c.mostRowsName.c_str(), c.mostRows,
                    c.mostColumnsName.c_str(), c.mostColumns);
        if (c.binary)
            std::printf("  most strings' bytes: %s %zu\n", c.mostStringsName.c_str(), c.mostStrings);
    }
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
