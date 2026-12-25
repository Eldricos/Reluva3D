// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/resource_archive.h"

#include "engines/odyssey/formats/resource_type.h"

#include <cstdio>
#include <fstream>

namespace reluva::odyssey {

std::vector<std::string> ResourceArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const Entry &e : _entries)
        names.push_back(resourceName(e.resref, e.type));
    return names;
}

bool ResourceArchive::has(std::string_view name) const {
    std::string resref;
    uint16_t type = 0;
    return parseResourceName(name, resref, type) && find(resref, type) != nullptr;
}

Error ResourceArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    std::string resref;
    uint16_t type = 0;
    const Entry *e = parseResourceName(name, resref, type) ? find(resref, type) : nullptr;
    if (!e)
        return Error::fail(std::string(name) + " is not in " + describe());
    return read(*e, out);
}

const ResourceArchive::Entry *ResourceArchive::find(std::string_view resref, uint16_t type) const {
    auto it = _byKey.find(resourceKey(resref, type));
    return it == _byKey.end() ? nullptr : &_entries[it->second];
}

Error ResourceArchive::read(const Entry &entry, std::vector<uint8_t> &out) const {
    return readFileRange(_path, entry.offset, entry.size, out);
}

void ResourceArchive::reset(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    _byKey.clear();
}

void ResourceArchive::add(Entry entry) {
    if (_byKey.emplace(resourceKey(entry.resref, entry.type), _entries.size()).second)
        _entries.push_back(std::move(entry));
}

Error readFileRange(const std::filesystem::path &path, uint64_t offset, size_t size, std::vector<uint8_t> &out) {
    out.resize(size);
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        out.clear();
        return Error::fail("Can't open " + path.generic_string());
    }
    in.seekg(std::streamoff(offset));
    if (size > 0 && !in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size))) {
        out.clear();
        return Error::fail("Can't read " + std::to_string(size) + " bytes at " + std::to_string(offset) + " from " +
                           path.generic_string());
    }
    return Error::success();
}

Error fileSize(const std::filesystem::path &path, uint64_t &out) {
    std::error_code ec;
    out = std::filesystem::file_size(path, ec);
    if (ec)
        return Error::fail("Can't open " + path.generic_string() + ": " + ec.message());
    return Error::success();
}

std::string signatureText(const uint8_t *p) {
    bool printable = true;
    for (int i = 0; i < 4; ++i)
        printable &= p[i] >= 0x20 && p[i] < 0x7f;
    if (printable)
        return '"' + std::string(reinterpret_cast<const char *>(p), 4) + '"';
    char hex[16];
    std::snprintf(hex, sizeof(hex), "%02x %02x %02x %02x", p[0], p[1], p[2], p[3]);
    return hex;
}

} // namespace reluva::odyssey
