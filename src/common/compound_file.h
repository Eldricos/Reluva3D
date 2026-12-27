// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Microsoft's compound files ("structured storage", OLE): a file system in
// one file, as Windows Installer databases (.msi) and old Office documents
// are stored. See docs/common/compound-file.md.

#include "common/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** One object in a compound file. */
struct CompoundFileEntry {
    enum class Type {
        kRoot,    ///< The root storage, always entries()[0].
        kStorage, ///< A folder of streams and storages.
        kStream,  ///< A file.
    };
    /** As stored, in UTF-16; a Windows Installer database packs its own names into it. */
    std::u16string name;
    Type type = Type::kStream;
    /** A stream's bytes; the root's is its mini stream's. */
    uint64_t size = 0;
    /** Its first sector: a mini sector for a stream smaller than the cutoff. */
    uint32_t start = 0;
    /** The storage it's in, by its index in entries(); -1 for the root. */
    int parent = -1;
};

/**
 * A compound file's streams and storages, as Microsoft's [MS-CFB] lays them
 * out: versions 3 (512-byte sectors) and 4 (4,096-byte ones). The whole file
 * is kept in memory: it is for small files, the largest an installer's
 * database of a few megabytes.
 */
class CompoundFile {
public:
    /**
     * Reads the file's header, its sector tables and its directory. Fails
     * on a file that isn't one, or whose tables or directory are damaged:
     * a chain that loops or leaves the file, an entry reached twice.
     */
    Error open(std::vector<uint8_t> file);

    /** Every storage and stream reached from the root, the root first, each storage before what it holds. */
    const std::vector<CompoundFileEntry> &entries() const { return _entries; }
    /** The entry named `name`, exactly, directly in the storage `parent` (the root by default); -1 if none. */
    int find(std::u16string_view name, int parent = 0) const;
    /** A stream's bytes; fails when its chain is damaged or ends before its size. */
    Error read(const CompoundFileEntry &stream, std::vector<uint8_t> &out) const;

private:
    // The sectors of the chain from `start`, in order, at most `limit` of them.
    Error chain(const std::vector<uint32_t> &table, uint32_t start, size_t limit, std::vector<uint32_t> &out) const;
    // `size` bytes of the chain from `start`, in sectors or in mini sectors.
    Error readChain(uint32_t start, uint64_t size, bool mini, std::vector<uint8_t> &out) const;
    Error readDirectory(uint32_t start);

    std::vector<uint8_t> _file;
    uint32_t _sectorSize = 512;
    uint32_t _miniSectorSize = 64;
    uint32_t _cutoff = 4096;
    bool _version3 = true;
    std::vector<uint32_t> _fat;
    std::vector<uint32_t> _miniFat;
    std::vector<uint8_t> _miniStream;
    std::vector<CompoundFileEntry> _entries;
};

} // namespace reluva
