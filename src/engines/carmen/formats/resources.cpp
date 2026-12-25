// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/resources.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <algorithm>
#include <numeric>
#include <string>
#include <utility>

namespace reluva::carmen {

namespace {

constexpr size_t kHeaderSize = 6;
constexpr size_t kCountSize = 2;
constexpr size_t kEntrySize = 8;

} // namespace

Error ResourceFile::open(const std::filesystem::path &path) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes))
        return Error::fail("It can't be read");
    return parse(std::move(bytes));
}

Error ResourceFile::parse(std::vector<uint8_t> bytes) {
    if (bytes.size() < kHeaderSize + kCountSize)
        return Error::fail("It's cut short");
    const size_t index = readLE32(bytes.data());
    const size_t indexSize = readLE16(bytes.data() + 4);
    if (index < kHeaderSize || index > bytes.size() || bytes.size() - index != indexSize || indexSize < kCountSize)
        return Error::fail("It isn't the size it says");
    const size_t count = readLE16(bytes.data() + index);
    if (indexSize != kCountSize + count * kEntrySize)
        return Error::fail("Its index is damaged");

    std::vector<Entry> entries;
    entries.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *at = bytes.data() + index + kCountSize + i * kEntrySize;
        const uint16_t id = readLE16(at);
        const size_t checksum = readLE32(at + 2);
        const size_t size = readLE16(at + 6);
        // The game too finds them by halving the list, so they have to be in order.
        if ((!entries.empty() && id <= entries.back().id) || checksum < kHeaderSize || checksum >= index ||
            size > index - checksum - 1)
            return Error::fail("Its index is damaged");
        const uint8_t *data = bytes.data() + checksum + 1;
        if (uint8_t(~std::accumulate(data, data + size, 0U)) != bytes[checksum])
            return Error::fail("Its resource " + std::to_string(id) + " is damaged");
        entries.push_back({id, uint32_t(checksum + 1), uint16_t(size)});
    }
    _bytes = std::move(bytes);
    _entries = std::move(entries);
    return Error::success();
}

std::span<const uint8_t> ResourceFile::get(uint16_t id) const {
    const auto found = std::ranges::lower_bound(_entries, id, {}, &Entry::id);
    if (found == _entries.end() || found->id != id)
        return {};
    return std::span(_bytes).subspan(found->offset, found->size);
}

} // namespace reluva::carmen
