// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// db.pak: the game's object definitions packed, each already split into
// its records. See docs/engines/stlegacy/formats/pak.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::stlegacy {

/** One of a packed file's `key = value` lines. */
struct PakRecord {
    /** The entry whose text the offsets are in: in the game's pak, always the record's own. */
    uint32_t owner = 0;
    /** Into that entry's text, each to a NUL-terminated string. */
    ///@{
    uint32_t keyOffset = 0;
    uint32_t valueOffset = 0;
    ///@}
};

/** One packed file. */
struct PakEntry {
    /** As stored, its case kept: a bare file name ("craft.odf"). */
    std::string name;
    /** Its text, from the blobs' start: the loose file's bytes as ODF reading leaves them, and a NUL. */
    ///@{
    uint32_t textOffset = 0;
    uint32_t textSize = 0;
    ///@}
    std::vector<PakRecord> records;
    /** The entries it includes, by index, in the order they're read. */
    std::vector<uint32_t> includes;
};

/** A whole db.pak, read into memory (2.5 MB in the game). */
class Pak {
public:
    /**
     * Reads the file, checking everything the program takes on trust: its
     * magic, that every offset is inside it and every string ends, and
     * that each owner and include is an entry.
     */
    Error read(std::vector<uint8_t> data);

    const std::vector<PakEntry> &entries() const { return _entries; }

    /**
     * The first entry whose name is `name`, ignoring ASCII case, as the
     * program's linear search finds it (0x62c2c0); -1 when none is.
     */
    int find(std::string_view name) const;

    /** An entry's text, with its NULs, the final one left out. */
    std::string_view text(const PakEntry &entry) const;
    /** A record's key and value, from its owner's text. */
    ///@{
    std::string_view key(const PakRecord &record) const;
    std::string_view value(const PakRecord &record) const;
    ///@}

private:
    std::string_view stringAt(uint32_t owner, uint32_t offset) const;

    std::vector<uint8_t> _data;
    size_t _base = 0; // where the blobs start: after the header and the entries
    std::vector<PakEntry> _entries;
};

/** The file's layout, for the tests that build one. */
///@{
constexpr uint32_t kPakMagic = 0x4b50444d; // "MDPK"
constexpr size_t kPakHeaderSize = 8;
constexpr size_t kPakEntrySize = 120;
constexpr size_t kPakNameSize = 100;
constexpr size_t kPakRecordSize = 12;
///@}

} // namespace reluva::stlegacy
