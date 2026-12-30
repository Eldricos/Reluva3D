// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MGF archives: the layout is in docs/engines/surfacethunder/formats/mgf.md,
// worked out from the game's eleven archives.

#include "engines/surfacethunder/formats/mgf.h"

#include "common/bytes.h"

#include <fstream>
#include <system_error>

namespace reluva::surfacethunder {

namespace {

constexpr uint32_t kMagic = 0x7346474d; // "MGFs"
// The two words after the mark, 1 and 1, which the game requires (0x451dca).
constexpr uint32_t kVersion = 0x00010001;
constexpr size_t kHeader = 0x18;
constexpr size_t kEntry = 16;
// The table's size, at most: Objects.mgf's, the largest, is 0x3de3 bytes.
constexpr uint32_t kMaxTable = 16 << 20;

bool readAt(const std::filesystem::path &file, uint64_t offset, size_t size, std::vector<uint8_t> &out) {
    std::ifstream in(file, std::ios::binary);
    out.resize(size);
    return in && in.seekg(std::streamoff(offset)) &&
           in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size));
}

} // namespace

Error MgfArchive::open(const std::filesystem::path &file) {
    _file = file;
    _bytes.clear();
    _description = file.string();
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(file, ec);
    std::vector<uint8_t> head;
    if (ec || size < kHeader || !readAt(file, 0, kHeader, head))
        return Error::fail("Couldn't read " + file.string());
    const uint32_t tableEnd = readLE32(head.data() + 0x10);
    if (readLE32(head.data()) != kMagic)
        return Error::fail(file.filename().string() + " isn't an MGF archive");
    if (tableEnd < kHeader || tableEnd > kMaxTable || tableEnd > size || !readAt(file, 0, tableEnd, head))
        return Error::fail(file.filename().string() + " is damaged");
    return readTable(head, size);
}

Error MgfArchive::openBytes(std::vector<uint8_t> bytes, std::string description) {
    _file.clear();
    _bytes = std::move(bytes);
    _description = std::move(description);
    if (_bytes.size() < kHeader || readLE32(_bytes.data()) != kMagic)
        return Error::fail(_description + " isn't an MGF archive");
    return readTable(_bytes, _bytes.size());
}

Error MgfArchive::readTable(const std::vector<uint8_t> &head, uint64_t archiveSize) {
    _entries.clear();
    _byName.clear();
    const uint8_t *d = head.data();
    const std::string name = _file.empty() ? _description : _file.filename().string();
    // The archive's own size, which the writer puts in, guards against a
    // copy cut short.
    const uint32_t count = readLE32(d + 0x0c);
    const uint32_t tableEnd = readLE32(d + 0x10);
    const uint32_t entries = readLE32(d + 0x14);
    if (readLE32(d + 0x04) != kVersion)
        return Error::fail(name + " isn't an MGF archive the game reads");
    if (readLE32(d + 0x08) != archiveSize || tableEnd > head.size() || entries < kHeader ||
        count > (tableEnd - entries) / kEntry)
        return Error::fail(name + " is damaged");
    _entries.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *e = d + entries + i * kEntry;
        MgfEntry &entry = _entries[i];
        const uint32_t nameAt = readLE32(e);
        entry.size = readLE32(e + 4);
        entry.time = readLE32(e + 8);
        entry.offset = readLE32(e + 12);
        if (nameAt >= tableEnd || uint64_t(entry.offset) + entry.size > archiveSize)
            return Error::fail(name + " is damaged");
        for (uint32_t at = nameAt; at < tableEnd && d[at]; ++at)
            entry.name.push_back(char(d[at]));
        _byName.emplace(normalizeArchiveName(entry.name), i);
    }
    return Error::success();
}

Error MgfArchive::readEntry(const MgfEntry &entry, std::vector<uint8_t> &out) const {
    if (_file.empty()) {
        out.assign(_bytes.begin() + entry.offset, _bytes.begin() + entry.offset + entry.size);
        return Error::success();
    }
    if (!readAt(_file, entry.offset, entry.size, out))
        return Error::fail("Couldn't read " + entry.name + " from " + _file.string());
    return Error::success();
}

std::vector<std::string> MgfArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const MgfEntry &e : _entries)
        names.push_back(e.name);
    return names;
}

bool MgfArchive::has(std::string_view name) const {
    return _byName.count(normalizeArchiveName(name)) != 0;
}

Error MgfArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    const auto it = _byName.find(normalizeArchiveName(name));
    if (it == _byName.end())
        return Error::fail(std::string(name) + " isn't in " + _description);
    return readEntry(_entries[it->second], out);
}

} // namespace reluva::surfacethunder
