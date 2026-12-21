// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Artech's data archives (Data/*.dat). See
// docs/engines/artech/games/wof2003/formats/dat.md.

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::artech {

/** What an entry holds, by the type number in the archive's table. */
enum DataType : uint32_t {
    kTypeUnknown = 0,
    kTypeBmp = 1,
    kTypeDopeTab = 2,
    kTypeUap = 3,
    kTypeNative = 4,
    kTypeGbmTexture = 5,
    kTypeGbmPicture = 6,
    kTypeGenericBitmap = 7,
    kTypeWave = 8,
    kTypeString = 9,
    kTypeUserCreated1 = 10,
    kTypeIndexTable = 11,
    kTypeChunky = 12,
    kTypeTextureArray = 13,
    kTypeModel = 14,
    kTypePose = 15,
    kTypeHmd = 16,
    kTypeMeshX = 17,
    kTypeJpeg = 18,
};

/** The program's own name for a type ("BMP", "UAP", "Wave", ...), or "?" past the table. */
const char *dataTypeName(uint32_t type);

/** One entry of an archive's table. */
struct DatEntry {
    uint32_t offset = 0;     // of its packed data, from the file's start
    uint32_t size = 0;       // unpacked
    uint32_t type = 0;       // a DataType
    uint32_t packedSize = 0; // of its zlib stream
};

/** An archive's header and table. */
struct DatHeader {
    // The u32 at 0x18, kept by the program beside the entry count
    // (0x439cf1) but never read again; its meaning isn't known.
    uint32_t unknown = 0;
    std::vector<DatEntry> entries;
};

constexpr size_t kDatHeaderSize = 0x1c;
constexpr size_t kDatEntrySize = 16;

/**
 * Reads an archive's header and table from its first bytes, replacing what
 * `out` held: kDatHeaderSize, then kDatEntrySize for each entry.
 * @return An error if it isn't an "Artech" archive of version 2.3, as the
 *         program checks, or the table is cut short.
 */
Error parseDatHeader(const std::vector<uint8_t> &data, DatHeader &out);

/** Unpacks an entry from its packed bytes, checking the size it comes to. */
Error unpackDatEntry(const DatEntry &entry, const uint8_t *packed, size_t packedSize, std::vector<uint8_t> &out);

/**
 * An archive on disk: open() reads the table, and read() each entry from the
 * file when asked for, so the file must stay where it is.
 */
class DatArchive {
public:
    Error open(const std::filesystem::path &path);

    const std::filesystem::path &path() const { return _path; }
    const std::vector<DatEntry> &entries() const { return _header.entries; }
    uint32_t unknown() const { return _header.unknown; }

    /** An entry's data, unpacked. */
    Error read(size_t index, std::vector<uint8_t> &out) const;

private:
    std::filesystem::path _path;
    DatHeader _header;
};

} // namespace reluva::artech
