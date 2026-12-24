// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * One of Blizzard's MPQ archives (docs/common/mpq.md), of the format's first
 * version: a file of its own, or put after a program.
 *
 * It keeps hashes of its files' names, not the names: a file can be read by
 * a name that isn't listed, and list() gives those of the archive's own
 * list and those told to addNames().
 */
class MpqArchive : public Archive {
public:
    /** How a file is kept. */
    struct Entry {
        uint32_t size = 0;
        uint32_t packedSize = 0;
        bool encrypted = false;
    };

    /** Reads its tables, and its own list of names if it has one. */
    Error open(const std::filesystem::path &path);

    /** Adds those of `names` the archive has to its list. */
    void addNames(const std::vector<std::string> &names);
    /**
     * The language, by its Windows number (0x407 German), a file is wanted
     * in where the archive has it in several; else it's the neutral one's.
     */
    void setLanguage(uint16_t language) { _language = language; }
    /** The languages a file is there in, 0 for the neutral one. */
    std::vector<uint16_t> languages(std::string_view name) const;

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override { return find(name) != nullptr; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.generic_string(); }

    /** How a file is kept; false if there's none of that name. */
    bool stat(std::string_view name, Entry &out) const;
    /** How many files it has, their names known or not, each language's counted. */
    size_t fileCount() const;

private:
    struct Slot {
        uint32_t nameA;
        uint32_t nameB;
        uint16_t language;
        uint32_t block;
    };
    struct Block {
        uint32_t offset; ///< From the archive's header.
        uint32_t packedSize;
        uint32_t size;
        uint32_t flags;
    };

    Error readTables(std::istream &in, uint64_t fileSize);
    std::vector<const Slot *> slots(std::string_view name) const;
    const Block *find(std::string_view name) const;

    std::filesystem::path _path;
    uint64_t _start = 0; ///< Where the header is in the file.
    uint32_t _sectorSize = 0;
    uint16_t _language = 0;
    std::vector<Slot> _slots;
    std::vector<Block> _blocks;
    std::map<std::string, std::string> _names; // normalised name -> as given
};

} // namespace reluva
