// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Windows Installer databases (.msi): their tables, read without Windows,
// and the files they install, where, and from which cabinet. See
// docs/common/msi.md.

#include "common/compound_file.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** A column of a table, as `_Columns` describes it. */
struct MsiColumn {
    std::string name;
    /** Its type, as stored: the low byte its width (an integer's bytes, a string's longest), and flags above. */
    uint16_t type = 0;

    /** Whether it holds text: an index into the string pool. */
    bool isString() const { return (type & 0x0c00) == 0x0c00; }
    /** Whether it names a stream (`Binary`'s `Data`), whose bytes are in "<table>.<key>". */
    bool isStream() const { return (type & 0x0c00) == 0x0800; }
    bool nullable() const { return type & 0x1000; }
    bool key() const { return type & 0x2000; }
};

/** A cell: null, a whole number, or text (UTF-8). A stream's cell is its marker, as a number. */
struct MsiValue {
    bool null = true;
    int32_t number = 0;
    std::string text;
};

/** A table, its rows in the order stored (by their keys). */
struct MsiTable {
    std::string name;
    std::vector<MsiColumn> columns;
    std::vector<std::vector<MsiValue>> rows;

    /** The column named `name`, exactly; -1 if none. */
    int column(std::string_view name) const;
};

/**
 * A Windows Installer database: its string pool, its tables' names and
 * columns, and each table read whole on request. Stored as a compound
 * file whose stream names are packed as the database packs them.
 */
class MsiDatabase {
public:
    /** Reads the compound file, the string pool, `_Tables` and `_Columns`; fails if it isn't a database. */
    Error open(std::vector<uint8_t> file);

    /** Every table's name, as `_Tables` lists them. */
    const std::vector<std::string> &tables() const { return _tables; }
    /**
     * One table, whole. A table listed with no stream has no rows; one not
     * listed, or whose stream isn't a whole number of rows, fails.
     */
    Error table(std::string_view name, MsiTable &out) const;
    /** A stream by its name as the database names it ("Binary.InstallScript", "Data1.cab"); fails if none. */
    Error stream(std::string_view name, std::vector<uint8_t> &out) const;
    /** The `Property` table's value for `name`; none if it isn't there. */
    std::optional<std::string> property(std::string_view name) const;

private:
    Error columnsOf(std::string_view table, std::vector<MsiColumn> &out) const;
    Error readRows(const std::vector<uint8_t> &stream, const std::vector<MsiColumn> &columns,
                   std::vector<std::vector<MsiValue>> &out) const;

    CompoundFile _file;
    std::vector<std::string> _strings; // [0], null
    int _stringWidth = 2;              // bytes in a string's index
    std::vector<std::string> _tables;
    std::map<std::string, std::vector<MsiColumn>, std::less<>> _columns;
};

/** A file the database installs. */
struct MsiFile {
    std::string key; ///< the `File` table's: its name in the cabinet
    std::string component;
    /** Under the folder installed to, '/' between parts, each folder and the file by its long name. */
    std::string path;
    uint32_t size = 0;
    int32_t sequence = 0; ///< its place in the cabinets, from 1
    int32_t attributes = 0;
    /** A program's or library's version; empty for a file whose MsiFileHash may hold its MD5. */
    std::string version;
};

/**
 * The files the database installs in the directory `root` (its key in the
 * `Directory` table: "INSTALLDIR") and below it, by Sequence, from the
 * `File`, `Component` and `Directory` tables. Components' conditions
 * aren't weighed: every component's files are given. Fails on a folder or
 * file name that would leave the folder, a parent that loops, or a file
 * whose component or folder isn't there.
 * @param elsewhere when given, counts the files that go outside `root`, which are left out.
 */
Error msiInstalledFiles(const MsiDatabase &db, std::string_view root, std::vector<MsiFile> &out,
                        size_t *elsewhere = nullptr);

/** A row of the `Media` table: a disc, and the cabinet holding its files. */
struct MsiMedia {
    int32_t diskId = 0;
    int32_t lastSequence = 0; ///< the last file it holds
    /** Its cabinet's file name; "#name" for a stream in the database; empty for loose files. */
    std::string cabinet;
    std::string volumeLabel;
};

/** The `Media` table, by DiskId. */
Error msiMedia(const MsiDatabase &db, std::vector<MsiMedia> &out);

/** The `MsiFileHash` table: each file's MD5, by its `File` key. A database without one gives none. */
Error msiFileHashes(const MsiDatabase &db, std::map<std::string, std::array<uint8_t, 16>> &out);

/** A stream's name as the database stores it: packed, a table's marked so. */
std::u16string msiPackedName(std::string_view name, bool table);
/** The other way: the name as the database writes it, a table's with "!" before it. */
std::string msiUnpackedName(std::u16string_view packed);

} // namespace reluva
