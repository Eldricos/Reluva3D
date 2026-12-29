// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/netimmerse/formats/pac_archive.h"

#include <cctype>
#include <cstring>
#include <fstream>

namespace reluva::netimmerse {

namespace {

// The header's 16 bytes and the files' count.
constexpr size_t kHeaderSize = 20;
// After an entry's name and its terminating zero, the game's DDFileAttr:
// the data's offset's high and low halves (MapViewOfFile's), its size and
// the FILETIME.
constexpr size_t kEntryFields = 20;
// FILETIME of 1970-01-01, in 100 ns units since 1601.
constexpr uint64_t kUnixEpoch = 116444736000000000ULL;

uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
uint64_t le64(const uint8_t *p) {
    return uint64_t(le32(p)) | uint64_t(le32(p + 4)) << 32;
}

void put32(std::vector<uint8_t> &out, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out[at + size_t(i)] = uint8_t(v >> (8 * i));
}

} // namespace

int64_t PacArchive::unixTime(uint64_t fileTime) {
    return fileTime < kUnixEpoch ? 0 : int64_t((fileTime - kUnixEpoch) / 10000000);
}

Error PacArchive::open(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    _byName.clear();
    _dataStart = 0;
    const std::string where = path.string();

    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Cannot open " + where);
    const uint64_t fileSize = static_cast<uint64_t>(in.tellg());
    uint8_t header[kHeaderSize];
    in.seekg(0);
    if (fileSize < kHeaderSize || !in.read(reinterpret_cast<char *>(header), kHeaderSize) ||
        std::memcmp(header, "PACK", 4) != 0)
        return Error::fail(where + " is not a .pac archive");

    const uint32_t totalSize = le32(header + 4);
    const uint32_t dataStart = le32(header + 12);
    const uint32_t count = le32(header + 16);
    if (totalSize != fileSize)
        return Error::fail(where + ": the header gives a size of " + std::to_string(totalSize) + ", the file has " +
                           std::to_string(fileSize) + " bytes");
    if (dataStart < kHeaderSize || dataStart > fileSize)
        return Error::fail(where + ": data start " + std::to_string(dataStart) + " is outside the file");
    // Each entry takes at least a one-letter name, its zero and the fields.
    if (count > (dataStart - kHeaderSize) / (2 + kEntryFields))
        return Error::fail(where + ": " + std::to_string(count) + " files can't fit in the directory");

    std::vector<uint8_t> dir(dataStart - kHeaderSize);
    if (!in.read(reinterpret_cast<char *>(dir.data()), std::streamsize(dir.size())))
        return Error::fail("Cannot read " + where);

    size_t pos = 0;
    _entries.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const std::string which = where + ": file " + std::to_string(i);
        const void *zero = std::memchr(dir.data() + pos, 0, dir.size() - pos);
        if (!zero)
            return Error::fail(which + "'s name runs past the directory");
        const size_t nameEnd = size_t(static_cast<const uint8_t *>(zero) - dir.data());
        if (nameEnd == pos)
            return Error::fail(which + " has no name");
        if (nameEnd + 1 + kEntryFields > dir.size())
            return Error::fail(which + " runs past the directory");
        Entry e;
        e.name.assign(reinterpret_cast<const char *>(dir.data() + pos), nameEnd - pos);
        const uint8_t *f = dir.data() + nameEnd + 1;
        e.offset = uint64_t(le32(f)) << 32 | le32(f + 4);
        e.size = le32(f + 8);
        e.modified = le64(f + 12);
        pos = nameEnd + 1 + kEntryFields;
        // Ambient.pac and LMap.pac list themselves (the packer must have
        // seen its own output file) with offset, size and date all 0: an
        // empty file, then.
        const bool placeholder = e.offset == 0 && e.size == 0;
        if (!placeholder && (e.offset < dataStart || e.offset + e.size > fileSize))
            return Error::fail(which + " (" + e.name + ") lies outside the archive's data");
        // Names are unique in the archives seen; should one repeat, the
        // first is the one found by name.
        _byName.emplace(normalizeArchiveName(e.name), _entries.size());
        _entries.push_back(std::move(e));
    }
    // Then the subdirectories' count (each a name and a directory of its
    // own, DDDirectory::Restore reads): 0 in every archive.
    if (pos + 4 > dir.size())
        return Error::fail(where + ": the directory ends before its subdirectories' count");
    if (const uint32_t subdirectories = le32(dir.data() + pos))
        return Error::fail(where + ": " + std::to_string(subdirectories) +
                           " subdirectories, which no archive seen has");
    _dataStart = dataStart;
    return Error::success();
}

std::vector<std::string> PacArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const Entry &e : _entries)
        names.push_back(e.name);
    return names;
}

const PacArchive::Entry *PacArchive::entry(std::string_view name) const {
    auto it = _byName.find(normalizeArchiveName(name));
    return it == _byName.end() ? nullptr : &_entries[it->second];
}

bool PacArchive::has(std::string_view name) const {
    return entry(name) != nullptr;
}

Error PacArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    const Entry *e = entry(name);
    if (!e)
        return Error::fail(std::string(name) + " not found in " + _path.string());
    return read(*e, out);
}

Error PacArchive::openReader(std::string_view name, ContentReadBudget budget,
                             std::unique_ptr<ContentReader> &out) const {
    const Entry *e = entry(name);
    if (!e)
        return Error::fail(std::string(name) + " not found in " + _path.string());
    if (e->size > budget.total)
        return Error::fail(_path.string() + ": " + e->name + ": larger than the read budget");
    std::vector<uint8_t> bytes;
    if (Error err = read(*e, bytes))
        return err;
    out = memoryContentReader(std::move(bytes), budget);
    return Error::success();
}

Error PacArchive::read(const Entry &e, std::vector<uint8_t> &out) const {
    const std::string where = _path.string() + ": " + e.name;
    // Opened per read so a const archive can be read from several threads.
    std::ifstream in(_path, std::ios::binary);
    out.resize(e.size);
    in.seekg(std::streamoff(e.offset));
    if (!in || (e.size && !in.read(reinterpret_cast<char *>(out.data()), std::streamsize(e.size))))
        return Error::fail("Cannot read " + where);
    return Error::success();
}

Error writePac(const std::vector<PacMember> &files, std::vector<uint8_t> &out) {
    // The game reads a name as at most 64 bytes, its zero among them.
    constexpr size_t kMaxName = 63;
    uint64_t directory = kHeaderSize + 4; // and the subdirectories' count, after the files
    uint64_t data = 0;
    for (const PacMember &file : files) {
        if (file.name.empty() || file.name.size() > kMaxName ||
            file.name.find_first_of(std::string_view("/\\\0", 3)) != std::string::npos)
            return Error::fail("A .pac can't hold a file named \"" + file.name + "\"");
        directory += file.name.size() + 1 + kEntryFields;
        data += file.bytes.size();
    }
    if (directory + data > UINT32_MAX)
        return Error::fail("A .pac can't be 4 GB or more");
    std::vector<uint8_t> pac(size_t(directory + data), 0);
    std::memcpy(pac.data(), "PACK", 4);
    put32(pac, 4, uint32_t(pac.size()));
    put32(pac, 12, uint32_t(directory));
    put32(pac, 16, uint32_t(files.size()));
    size_t at = kHeaderSize;
    size_t offset = size_t(directory);
    for (const PacMember &file : files) {
        for (const char c : file.name)
            pac[at++] = uint8_t(std::toupper(static_cast<unsigned char>(c)));
        at += 1 + 4; // its zero, and the offset's high half
        put32(pac, at, uint32_t(offset));
        put32(pac, at + 4, uint32_t(file.bytes.size()));
        put32(pac, at + 8, uint32_t(file.modified));
        put32(pac, at + 12, uint32_t(file.modified >> 32));
        at += 16;
        if (!file.bytes.empty())
            std::memcpy(pac.data() + offset, file.bytes.data(), file.bytes.size());
        offset += file.bytes.size();
    }
    out = std::move(pac);
    return Error::success();
}

} // namespace reluva::netimmerse
