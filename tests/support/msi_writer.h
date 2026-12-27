// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds small Windows Installer databases for tests: a compound file with
// a string pool, _Tables, _Columns and each table's stream, their names
// packed, as docs/common/msi.md lays them out.

#pragma once

#include "tests/support/compound_file_writer.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::test {

/** A cell: null, a number, or text (its bytes in the database's code page). */
struct MsiCell {
    MsiCell() = default;
    MsiCell(int32_t n) : null(false), number(n) {} // NOLINT(google-explicit-constructor): cells read as values
    MsiCell(const char *s) : null(false), text(s), isText(true) {} // NOLINT(google-explicit-constructor): the same
    bool null = true;
    int32_t number = 0;
    std::string text;
    bool isText = false;
};

/** A table: its columns, each a name and a type as `_Columns` stores it (0x0d48, 0x0502...), and its rows. */
struct MsiTableData {
    std::string name;
    std::vector<std::pair<std::string, uint16_t>> columns;
    std::vector<std::vector<MsiCell>> rows;
    /** Listed in `_Tables` with no stream, as a table without rows is. */
    bool noStream = false;
    /** When not empty: the table's stream, in place of its rows'. */
    std::vector<uint8_t> stream{};
};

/** How to store it. */
struct MsiLayout {
    uint16_t codePage = 1252;
    /** Strings' indexes in three bytes, as the pool's flag says. */
    bool longIndexes = false;
    /** Streams of its own beside the tables', by their names unpacked ("Binary.Icon"). */
    std::vector<std::pair<std::string, std::vector<uint8_t>>> streams;
};

/** A name packed as the database stores stream names: `table` marks a table's. */
inline std::u16string packMsiName(std::string_view name, bool table) {
    constexpr std::string_view kChars = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._";
    std::u16string out;
    if (table)
        out.push_back(0x4840);
    for (size_t i = 0; i < name.size(); ++i) {
        const size_t a = kChars.find(name[i]);
        const size_t b = i + 1 < name.size() ? kChars.find(name[i + 1]) : std::string_view::npos;
        if (a != std::string_view::npos && b != std::string_view::npos) {
            out.push_back(char16_t(0x3800 + a + (b << 6)));
            ++i;
        } else if (a != std::string_view::npos && i + 1 == name.size()) {
            out.push_back(char16_t(0x4800 + a));
        } else {
            out.push_back(char16_t(uint8_t(name[i])));
        }
    }
    return out;
}

/** The database holding `tables`. */
inline std::vector<uint8_t> makeMsi(const std::vector<MsiTableData> &tables, const MsiLayout &layout = {}) {
    std::vector<std::string> strings;
    std::map<std::string, uint32_t> ids;
    const auto id = [&](const std::string &s) {
        const auto [it, added] = ids.emplace(s, uint32_t(strings.size() + 1));
        if (added)
            strings.push_back(s);
        return it->second;
    };
    const size_t refBytes = layout.longIndexes ? 3 : 2;
    const auto put = [](std::vector<uint8_t> &b, uint32_t v, size_t n) {
        for (size_t i = 0; i < n; ++i)
            b.push_back(uint8_t(v >> (8 * i)));
    };
    // One column's cells, stored as the reader expects them by its type.
    const auto cells = [&](std::vector<uint8_t> &b, uint16_t type, const std::vector<MsiCell> &column) {
        for (const MsiCell &c : column) {
            if ((type & 0x0c00) == 0x0c00)
                put(b, c.null ? 0 : id(c.text), refBytes);
            else if ((type & 0x0c00) == 0x0800)
                put(b, c.null ? 0 : uint32_t(c.number), 2);
            else if ((type & 0xff) == 2)
                put(b, c.null ? 0 : uint32_t(c.number + 0x8000), 2);
            else
                put(b, c.null ? 0 : uint32_t(c.number) ^ 0x80000000u, 4);
        }
    };
    std::vector<CompoundEntry> streams;
    std::vector<MsiCell> tableNames;
    std::vector<MsiCell> colTable;
    std::vector<MsiCell> colNumber;
    std::vector<MsiCell> colName;
    std::vector<MsiCell> colType;
    for (const MsiTableData &t : tables) {
        tableNames.emplace_back(t.name.c_str());
        for (size_t c = 0; c < t.columns.size(); ++c) {
            colTable.emplace_back(t.name.c_str());
            colNumber.emplace_back(int32_t(c + 1));
            colName.emplace_back(t.columns[c].first.c_str());
            colType.emplace_back(int32_t(t.columns[c].second));
        }
        if (t.noStream)
            continue;
        std::vector<uint8_t> b = t.stream;
        for (size_t c = 0; c < t.columns.size() && t.stream.empty(); ++c) {
            std::vector<MsiCell> column;
            for (const auto &row : t.rows)
                column.push_back(row[c]);
            cells(b, t.columns[c].second, column);
        }
        streams.push_back({packMsiName(t.name, true), b, false, u""});
    }
    std::vector<uint8_t> b;
    cells(b, 0x2d00, tableNames);
    streams.push_back({packMsiName("_Tables", true), b, false, u""});
    b.clear();
    cells(b, 0x2d00, colTable);
    cells(b, 0x2502, colNumber);
    cells(b, 0x2d00, colName);
    cells(b, 0x0502, colType);
    streams.push_back({packMsiName("_Columns", true), b, false, u""});
    for (const auto &[name, data] : layout.streams)
        streams.push_back({packMsiName(name, false), data, false, u""});

    std::vector<uint8_t> pool;
    std::vector<uint8_t> text;
    put(pool, layout.codePage, 2);
    put(pool, layout.longIndexes ? 0x8000 : 0, 2);
    for (const std::string &s : strings) {
        put(pool, uint32_t(s.size()), 2);
        put(pool, 1, 2);
        text.insert(text.end(), s.begin(), s.end());
    }
    streams.push_back({packMsiName("_StringPool", true), pool, false, u""});
    streams.push_back({packMsiName("_StringData", true), text, false, u""});
    return makeCompoundFile(streams);
}

} // namespace reluva::test
