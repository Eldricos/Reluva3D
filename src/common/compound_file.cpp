// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Laid out as Microsoft's published [MS-CFB] has it: see
// docs/common/compound-file.md.

#include "common/compound_file.h"

#include "common/bytes.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace {

constexpr uint8_t kSignature[8] = {0xd0, 0xcf, 0x11, 0xe0, 0xa1, 0xb1, 0x1a, 0xe1};
constexpr size_t kHeaderSize = 512;
constexpr size_t kHeaderDifat = 109; // FAT sectors listed in the header itself
constexpr size_t kEntrySize = 128;
constexpr uint32_t kLastRegular = 0xfffffffa; // above it, the special values
constexpr uint32_t kEndOfChain = 0xfffffffe;
constexpr uint32_t kNoStream = 0xffffffff;

} // namespace

Error CompoundFile::open(std::vector<uint8_t> file) {
    _file = std::move(file);
    _fat.clear();
    _miniFat.clear();
    _miniStream.clear();
    _entries.clear();
    const uint8_t *h = _file.data();
    if (_file.size() < kHeaderSize || !std::equal(std::begin(kSignature), std::end(kSignature), h))
        return Error::fail("Not a compound file");
    const uint16_t major = readLE16(h + 26);
    const uint16_t sectorShift = readLE16(h + 30);
    if (readLE16(h + 28) != 0xfffe || !((major == 3 && sectorShift == 9) || (major == 4 && sectorShift == 12)) ||
        readLE16(h + 32) != 6 || readLE32(h + 56) != 4096)
        return Error::fail("A compound file of a version or layout not read");
    _version3 = major == 3;
    _sectorSize = 1u << sectorShift;
    _miniSectorSize = 64;
    _cutoff = 4096;
    // Sector 0 starts one sector in: a version 4 header fills a whole one.
    const size_t sectors = std::max<size_t>(_file.size() / _sectorSize, 1) - 1;
    const auto sector = [&](uint32_t n) -> const uint8_t * {
        return n < sectors ? _file.data() + (size_t(n) + 1) * _sectorSize : nullptr;
    };

    // Where the FAT's sectors are: 109 in the header, the rest in a chain of DIFAT sectors.
    const uint32_t fatSectors = readLE32(h + 44);
    if (fatSectors > sectors)
        return Error::fail("A compound file's FAT is larger than the file");
    std::vector<uint32_t> fatAt;
    for (size_t i = 0; i < kHeaderDifat && fatAt.size() < fatSectors; ++i)
        fatAt.push_back(readLE32(h + 76 + i * 4));
    const size_t perDifat = _sectorSize / 4 - 1; // its last entry is the next DIFAT sector
    uint32_t difat = readLE32(h + 68);
    for (uint32_t n = readLE32(h + 72); fatAt.size() < fatSectors; --n) {
        const uint8_t *s = sector(difat);
        if (!s || n == 0)
            return Error::fail("A compound file's DIFAT ends early");
        for (size_t i = 0; i < perDifat && fatAt.size() < fatSectors; ++i)
            fatAt.push_back(readLE32(s + i * 4));
        difat = readLE32(s + perDifat * 4);
    }
    for (const uint32_t at : fatAt) {
        const uint8_t *s = sector(at);
        if (!s)
            return Error::fail("A compound file's FAT sector is past its end");
        for (size_t i = 0; i < _sectorSize / 4; ++i)
            _fat.push_back(readLE32(s + i * 4));
    }

    std::vector<uint32_t> chained;
    if (readLE32(h + 64) > sectors)
        return Error::fail("A compound file's mini FAT is larger than the file");
    if (Error e = chain(_fat, readLE32(h + 60), readLE32(h + 64), chained))
        return e;
    for (const uint32_t at : chained) {
        const uint8_t *s = sector(at);
        if (!s)
            return Error::fail("A compound file's mini FAT is past its end");
        for (size_t i = 0; i < _sectorSize / 4; ++i)
            _miniFat.push_back(readLE32(s + i * 4));
    }
    if (Error e = readDirectory(readLE32(h + 48)))
        return e;
    return readChain(_entries[0].start, _entries[0].size, false, _miniStream);
}

Error CompoundFile::chain(const std::vector<uint32_t> &table, uint32_t start, size_t limit,
                          std::vector<uint32_t> &out) const {
    out.clear();
    // `limit` ends a chain that goes round, too.
    for (uint32_t at = start; at != kEndOfChain && out.size() < limit; at = table[at]) {
        if (at > kLastRegular || at >= table.size())
            return Error::fail("A compound file's sector chain is damaged");
        out.push_back(at);
    }
    return Error::success();
}

Error CompoundFile::readChain(uint32_t start, uint64_t size, bool mini, std::vector<uint8_t> &out) const {
    out.clear();
    const uint32_t unit = mini ? _miniSectorSize : _sectorSize;
    const std::vector<uint8_t> &from = mini ? _miniStream : _file;
    const uint64_t count = (size + unit - 1) / unit;
    if (size > from.size())
        return Error::fail("A compound file's stream is larger than the file");
    std::vector<uint32_t> sectors;
    if (Error e = chain(mini ? _miniFat : _fat, start, size_t(count), sectors))
        return e;
    if (sectors.size() < count)
        return Error::fail("A compound file's stream ends before its size");
    out.reserve(size_t(size));
    for (const uint32_t at : sectors) {
        const size_t offset = mini ? size_t(at) * unit : (size_t(at) + 1) * unit;
        // The file's last sector may be cut short where its data ends.
        const size_t n = size_t(std::min<uint64_t>(unit, size - out.size()));
        if (offset > from.size() || from.size() - offset < n)
            return Error::fail("A compound file's stream is past its end");
        out.insert(out.end(), from.begin() + std::ptrdiff_t(offset), from.begin() + std::ptrdiff_t(offset + n));
    }
    return Error::success();
}

Error CompoundFile::readDirectory(uint32_t start) {
    std::vector<uint32_t> sectors;
    if (Error e = chain(_fat, start, _file.size() / _sectorSize, sectors))
        return e;
    std::vector<uint8_t> dir;
    for (const uint32_t at : sectors) {
        const size_t offset = (size_t(at) + 1) * _sectorSize;
        if (offset + _sectorSize > _file.size())
            return Error::fail("A compound file's directory is past its end");
        dir.insert(dir.end(), _file.begin() + std::ptrdiff_t(offset),
                   _file.begin() + std::ptrdiff_t(offset + _sectorSize));
    }
    const size_t count = dir.size() / kEntrySize;
    if (count == 0 || dir[66] != 5)
        return Error::fail("A compound file without its root");
    // Each storage's entries are a tree of siblings below its child; walked
    // without recursion, as a damaged file could make one as deep as it has entries.
    std::vector<bool> seen(count);
    std::vector<std::pair<uint32_t, int>> pending = {{0, -1}}; // (entry, the storage it's in)
    while (!pending.empty()) {
        const auto [id, parent] = pending.back();
        pending.pop_back();
        if (id == kNoStream)
            continue;
        if (id >= count || seen[id])
            return Error::fail("A compound file's directory is damaged");
        seen[id] = true;
        const uint8_t *e = dir.data() + size_t(id) * kEntrySize;
        const uint16_t nameBytes = readLE16(e + 64);
        const uint8_t type = e[66];
        if (nameBytes < 2 || nameBytes > 64 || nameBytes % 2 || (type != 1 && type != 2 && type != 5) ||
            (type == 5) != (id == 0))
            return Error::fail("A compound file's directory is damaged");
        CompoundFileEntry entry;
        for (size_t i = 0; i + 1 < nameBytes / 2u; ++i)
            entry.name.push_back(char16_t(readLE16(e + i * 2)));
        entry.type = type == 5   ? CompoundFileEntry::Type::kRoot
                     : type == 1 ? CompoundFileEntry::Type::kStorage
                                 : CompoundFileEntry::Type::kStream;
        entry.start = readLE32(e + 116);
        // Older writers left a version 3 file's high half unset ([MS-CFB] 2.6.3).
        entry.size = _version3 ? readLE32(e + 120) : readLE64(e + 120);
        entry.parent = parent;
        _entries.push_back(entry);
        if (id != 0) {
            pending.emplace_back(readLE32(e + 68), parent);
            pending.emplace_back(readLE32(e + 72), parent);
        }
        if (type != 2)
            pending.emplace_back(readLE32(e + 76), int(_entries.size() - 1));
    }
    return Error::success();
}

int CompoundFile::find(std::u16string_view name, int parent) const {
    for (size_t i = 0; i < _entries.size(); ++i)
        if (_entries[i].parent == parent && _entries[i].name == name)
            return int(i);
    return -1;
}

Error CompoundFile::read(const CompoundFileEntry &stream, std::vector<uint8_t> &out) const {
    if (stream.type != CompoundFileEntry::Type::kStream)
        return Error::fail("Not a stream");
    return readChain(stream.start, stream.size, stream.size < _cutoff, out);
}

} // namespace reluva
