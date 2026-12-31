// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/read.h"

#include <algorithm>
#include <bit>
#include <fstream>

namespace reluva::factor5 {

bool readPart(const std::filesystem::path &file, uint64_t offset, size_t size, std::vector<uint8_t> &out) {
    out.assign(size, 0);
    std::ifstream in(file, std::ios::binary);
    in.seekg(std::streamoff(offset));
    return bool(in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size)));
}

std::vector<std::string> entryNames(const std::vector<ArchiveEntry> &entries) {
    std::vector<std::string> names;
    names.reserve(entries.size());
    for (const ArchiveEntry &entry : entries)
        names.push_back(entry.name);
    return names;
}

Error readEntry(const Archive &archive, const std::filesystem::path &file, const std::vector<ArchiveEntry> &entries,
                const std::unordered_map<std::string, size_t> &byName, std::string_view name,
                std::vector<uint8_t> &out) {
    out.clear();
    const auto it = byName.find(normalizeArchiveName(name));
    if (it == byName.end())
        return Error::fail(archive.describe() + " has no " + std::string(name));
    const ArchiveEntry &entry = entries[it->second];
    if (!readPart(file, entry.offset, entry.size, out))
        return Error::fail(archive.describe() + ": can't read " + std::string(name));
    return Error::success();
}

std::string readName(std::span<const uint8_t> data, size_t at, size_t size) {
    const auto field = data.subspan(at, size);
    return {field.begin(), std::find(field.begin(), field.end(), uint8_t(0))};
}

float readFloat(const uint8_t *p) {
    return std::bit_cast<float>(readLE32(p));
}

} // namespace reluva::factor5
