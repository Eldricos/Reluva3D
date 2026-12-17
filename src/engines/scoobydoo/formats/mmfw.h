// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::scoobydoo {

/** What an MMFW resource file holds, by the tag it starts with. */
enum class ResourceKind {
    kPictures, // "MMFW Pictures": .MMP
    kSounds,   // "MMFW Sounds": .MMA
    kFilms,    // "MMFW Films": .MMF
    kScripts,  // "MMFW Scripts": .MMS
};

/** The kind's tag, as the file's first 16 bytes hold it ("MMFW Pictures"). */
const char *resourceTag(ResourceKind kind);

/** One entry of a resource file: where its data is, and its name if the file names them. */
struct ResourceEntry {
    std::string name;      // empty in a scripts file, whose entries have no names in this table
    uint32_t offset = 0;   // in the file
    uint32_t size = 0;     // up to the next entry
    uint32_t modified = 0; // seconds since 1904, as a Macintosh keeps time; 0 if none
};

/**
 * An MMFW resource file: its header, the offset of each entry, and for
 * pictures, sounds and films each entry's name and time
 * (docs/engines/scoobydoo/games/jinx/formats/mmfw.md). Each kind's own
 * table, after those, is left to the reader of that kind, from
 * tableOffset(). The file is kept by its path; entries are read when asked.
 */
class ResourceFile {
public:
    /** Reads the header and the tables, and checks what they say against the file's size. */
    Error open(const std::filesystem::path &path);

    ResourceKind kind() const { return _kind; }
    /** Whether its numbers are big-endian ("MM"), as all but the scripts' are, or little-endian ("II"). */
    bool bigEndian() const { return _bigEndian; }
    /** The header's version: 3 in every file the program reads. */
    uint16_t version() const { return _version; }
    /** The CRC the header holds, of the file from byte 0x18 on (see checksum()). */
    uint32_t storedChecksum() const { return _checksum; }
    /** The file's number, which the scripts name it by: 0, 1000, 2000, 3000 or 10000. */
    uint16_t field18() const { return _field18; }
    /**
     * The header's two time stamps: the program accepts the file only if
     * one is the value it holds for the file's kind and number (0x4241c0).
     */
    ///@{
    uint32_t field1a() const { return _field1a; }
    uint32_t field1e() const { return _field1e; }
    ///@}
    const std::vector<ResourceEntry> &entries() const { return _entries; }
    /**
     * Where the kind's own table starts: after the names and times in a
     * file that has them, else after the offsets.
     */
    uint32_t tableOffset() const { return _tableOffset; }
    /** The index of the entry named `name` (in any case), or -1. */
    int find(const std::string &name) const;

    /** Entry `index`'s bytes. */
    Error read(size_t index, std::vector<uint8_t> &out) const;
    /** The bytes from `offset` to the first entry's data: the tables. */
    Error readTables(std::vector<uint8_t> &out) const;
    /** The CRC of the file from byte 0x18 on, as the program checks it: equal to storedChecksum() in a whole file. */
    Error checksum(uint32_t &out) const;

private:
    std::filesystem::path _path;
    uint64_t _fileSize = 0;
    ResourceKind _kind = ResourceKind::kPictures;
    bool _bigEndian = true;
    uint16_t _version = 0;
    uint32_t _checksum = 0;
    uint16_t _field18 = 0;
    uint32_t _field1a = 0;
    uint32_t _field1e = 0;
    uint32_t _tableOffset = 0;
    std::vector<ResourceEntry> _entries;
};

/**
 * The checksum MMFW files keep, run on from `crc` (0 for a file's): a
 * CRC-32's byte loop, high bit first, but with a table of its own whose
 * entry i is 0x04C11DB7 shifted by each bit set in i, XORed together.
 * That's a true CRC's table for the low six bits only, so the result isn't
 * CRC-32/MPEG-2's.
 */
uint32_t mmfwCrc(uint32_t crc, const uint8_t *data, size_t size);

/** A Macintosh time (seconds since 1 January 1904) as seconds since 1970, as Unix keeps time. */
inline int64_t macToUnixTime(uint32_t mac) {
    return int64_t(mac) - 2082844800;
}

} // namespace reluva::scoobydoo
