// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/bundle.h"

#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

#include <system_error>
#include <utility>

namespace reluva::factor5 {

Error BundleArchive::open(const std::filesystem::path &path) {
    _path = path;
    _holdsFiles = false;
    _entries.clear();
    _byName.clear();
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(path, ec);
    std::vector<uint8_t> head;
    if (ec || !readPart(path, 0, 2 * kBundleChunkHeader, head) || readLE32(head.data()) != tagLE('B', 'U', 'N', 'D') ||
        readLE32(&head[8]) != tagLE('B', 'N', 'H', 'D'))
        return Error::fail(describe() + " isn't a bundle");
    const Error damaged = Error::fail(describe() + " is damaged");
    const uint64_t indexSize = readBE32(&head[12]);
    const uint64_t indexEnd = 2 * kBundleChunkHeader + indexSize;
    std::vector<uint8_t> index;
    if (indexEnd > size || indexSize < kBundleEntries ||
        !readPart(path, 2 * kBundleChunkHeader, size_t(indexSize), index))
        return damaged;
    const size_t count = readLE16(&index[kBundleCount]);
    if (kBundleEntries + count * kBundleEntrySize > index.size())
        return damaged;

    std::vector<uint8_t> chunk;
    if (indexEnd < size) {
        if (!readPart(path, indexEnd, kBundleChunkHeader, chunk) || readLE32(chunk.data()) != tagLE('B', 'N', 'D', 'T'))
            return damaged;
        _holdsFiles = true;
    }
    const uint64_t files = indexEnd + kBundleChunkHeader;
    const uint8_t key = index[kBundleKey];
    for (size_t i = 0; i < count; ++i) {
        uint8_t *entry = &index[kBundleEntries + i * kBundleEntrySize];
        for (size_t c = 0; c < kBundleNameSize; ++c)
            entry[c] ^= key;
        ArchiveEntry file;
        file.name = readName(index, size_t(entry - index.data()), kBundleNameSize);
        file.size = readLE32(entry + kBundleNameSize);
        file.offset = files + readLE32(entry + kBundleNameSize + 4);
        if (_holdsFiles && file.offset + file.size > size)
            return damaged;
        _byName.emplace(normalizeArchiveName(file.name), _entries.size());
        _entries.push_back(std::move(file));
    }
    return Error::success();
}

std::vector<std::string> BundleArchive::list() const {
    return entryNames(_entries);
}

bool BundleArchive::has(std::string_view name) const {
    return _byName.contains(normalizeArchiveName(name));
}

Error BundleArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    if (!_holdsFiles) {
        out.clear();
        return Error::fail(describe() + " only lists its files");
    }
    return readEntry(*this, _path, _entries, _byName, name, out);
}

} // namespace reluva::factor5
