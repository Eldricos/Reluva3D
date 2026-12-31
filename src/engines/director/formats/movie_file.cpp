// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/movie_file.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <algorithm>
#include <span>

namespace reluva::director {

namespace {

constexpr uint32_t kChunkHeader = 8; // a name and a size
constexpr uint32_t kMapHeader = 24;
constexpr uint32_t kMapRecord = 20;
constexpr uint32_t kKeysHeader = 12;
constexpr uint32_t kKeysRecord = 12;
constexpr uint32_t kFirstChunk = 12; // `imap`, after the file's own header and what it is

/** A chunk's name: the file is little-endian, so its letters are backwards. */
std::string nameAt(std::span<const uint8_t> data, uint64_t at) {
    std::string name(data.begin() + ptrdiff_t(at), data.begin() + ptrdiff_t(at + 4));
    std::reverse(name.begin(), name.end());
    return name;
}

/** Whether a chunk named `name`, of `size` bytes, starts at `at` and has them all. */
bool chunkIsAt(std::span<const uint8_t> data, uint64_t at, const std::string &name, uint32_t size) {
    return at + kChunkHeader + size <= data.size() && nameAt(data, at) == name &&
           readLE32(data.data() + at + 4) == size;
}

} // namespace

Error MovieFile::open(const std::filesystem::path &file) {
    _chunks.clear();
    _belonging.clear();
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return Error::fail("can't be read");
    const uint64_t size = data.size();
    if (size < kFirstChunk || nameAt(data, 0) != "RIFX")
        return Error::fail("isn't a Director movie or cast");
    const std::string kind = nameAt(data, 8);
    if (kind != "MV93" && kind != "MC95")
        return Error::fail("isn't a Director movie or cast");
    // A file can end without the byte that makes its last chunk's length even.
    const uint32_t whole = readLE32(data.data() + 4);
    if (uint64_t(whole) + kChunkHeader > size + 1)
        return Error::fail("is cut short");

    // `imap` has the number of maps, then the map's place.
    if (size < kFirstChunk + kChunkHeader + 8 || nameAt(data, kFirstChunk) != "imap")
        return Error::fail("has no map of its chunks");
    const uint64_t map = readLE32(data.data() + kFirstChunk + kChunkHeader + 4);
    if (map + kChunkHeader + kMapHeader > size || nameAt(data, map) != "mmap")
        return Error::fail("has no map of its chunks");
    const uint32_t mapSize = readLE32(data.data() + map + 4);
    const uint64_t records = map + kChunkHeader + kMapHeader;
    const uint32_t used = readLE32(data.data() + map + kChunkHeader + 8);
    if (map + kChunkHeader + mapSize > size || kMapHeader + uint64_t(used) * kMapRecord > mapSize || used == 0)
        return Error::fail("has a damaged map of its chunks");

    std::vector<Chunk> chunks(used);
    chunks[0] = {"RIFX", kChunkHeader, whole};
    for (uint32_t i = 1; i < used; ++i) {
        const uint64_t record = records + uint64_t(i) * kMapRecord;
        const std::string name = nameAt(data, record);
        if (name == "free" || name == "junk")
            continue;
        const uint32_t length = readLE32(data.data() + record + 4);
        const uint32_t at = readLE32(data.data() + record + 8);
        if (!chunkIsAt(data, at, name, length))
            return Error::fail("has a damaged chunk, number " + std::to_string(i));
        chunks[i] = {name, at + kChunkHeader, length};
    }
    _data = std::move(data);
    _chunks = std::move(chunks);
    _isCast = kind == "MC95";
    if (Error err = readKeys()) {
        _chunks.clear();
        return err;
    }
    return Error::success();
}

Error MovieFile::readKeys() {
    const std::span<const uint8_t> keys = data(find("KEY*"));
    if (find("KEY*") == 0)
        return Error::success();
    if (keys.size() < kKeysHeader)
        return Error::fail("has a damaged list of what belongs to what");
    const uint64_t used = readLE32(keys.data() + 8);
    if (kKeysHeader + used * kKeysRecord > keys.size())
        return Error::fail("has a damaged list of what belongs to what");
    for (uint64_t i = 0; i < used; ++i) {
        const uint64_t at = kKeysHeader + i * kKeysRecord;
        const uint32_t chunk = readLE32(keys.data() + at);
        const std::string name = nameAt(keys, at + 8);
        // Records of chunks that are gone stay in the list.
        if (chunk < _chunks.size() && _chunks[chunk].name == name)
            _belonging.try_emplace({readLE32(keys.data() + at + 4), name}, chunk);
    }
    return Error::success();
}

std::span<const uint8_t> MovieFile::data(uint32_t chunk) const {
    if (chunk == 0 || chunk >= _chunks.size() || _chunks[chunk].name.empty())
        return {};
    return std::span(_data).subspan(_chunks[chunk].offset, _chunks[chunk].size);
}

uint32_t MovieFile::find(const std::string &name) const {
    const auto found = std::find_if(_chunks.begin(), _chunks.end(), [&](const Chunk &c) { return c.name == name; });
    return found == _chunks.end() ? 0 : uint32_t(found - _chunks.begin());
}

uint32_t MovieFile::belonging(uint32_t owner, const std::string &name) const {
    const auto found = _belonging.find({owner, name});
    return found == _belonging.end() ? 0 : found->second;
}

} // namespace reluva::director
