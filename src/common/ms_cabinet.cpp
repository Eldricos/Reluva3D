// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/ms_cabinet.h"

#include "common/bytes.h"
#include "common/inflate.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace {

constexpr size_t kHeaderSize = 36;
constexpr size_t kFolderSize = 8;
constexpr size_t kFileSize = 16;
constexpr size_t kBlockSize = 8;
constexpr size_t kMostUnpacked = 32768; // of a block

constexpr uint16_t kInSet = 0x3; // it goes on from another, or in another
constexpr uint16_t kHasReserve = 0x4;

constexpr uint16_t kMethod = 0xf;
constexpr uint16_t kStored = 0;
constexpr uint16_t kMsZip = 1;

// The bytes as 32-bit numbers, one over the other; those left at the end as
// one number, the first highest.
uint32_t checksum(std::span<const uint8_t> data, uint32_t sum) {
    const size_t whole = data.size() / 4 * 4;
    for (size_t i = 0; i < whole; i += 4)
        sum ^= readLE32(&data[i]);
    uint32_t rest = 0;
    for (size_t i = whole; i < data.size(); ++i)
        rest = rest << 8 | data[i];
    return sum ^ rest;
}

struct Reserve {
    size_t folder = 0;
    size_t block = 0;
};

// A folder is one stream, which its files are parts of.
Error unpackFolder(std::span<const uint8_t> file, const uint8_t *record, const Reserve &reserve, size_t maxSize,
                   std::vector<uint8_t> &out) {
    const Error damaged = Error::fail("the cabinet is damaged or cut short");
    size_t at = readLE32(record);
    const uint32_t blocks = readLE16(record + 4);
    const uint16_t method = readLE16(record + 6) & kMethod;
    if (method != kStored && method != kMsZip)
        return Error::fail("the cabinet is packed by a method Reluva doesn't know");
    for (uint32_t i = 0; i < blocks; ++i) {
        const size_t header = kBlockSize + reserve.block;
        if (at > file.size() || file.size() - at < header)
            return damaged;
        const uint32_t sum = readLE32(&file[at]);
        const size_t packed = readLE16(&file[at + 4]);
        const size_t unpacked = readLE16(&file[at + 6]);
        if (file.size() - at - header < packed || unpacked > kMostUnpacked)
            return damaged;
        const std::span<const uint8_t> data = file.subspan(at + header, packed);
        if (sum && sum != checksum(file.subspan(at + 4, header - 4), checksum(data, 0)))
            return damaged;
        const size_t end = out.size() + unpacked;
        if (end > maxSize)
            return Error::fail("the cabinet is too large");
        if (method == kStored) {
            out.insert(out.end(), data.begin(), data.end());
        } else {
            // A deflate stream each, which copies from the blocks before it.
            size_t used = 0;
            if (packed < 2 || data[0] != 'C' || data[1] != 'K' ||
                inflateMore(data.data() + 2, packed - 2, out, used, end))
                return damaged;
        }
        if (out.size() != end)
            return damaged;
        at += header + packed;
    }
    return Error::success();
}

Error unpack(std::span<const uint8_t> file, size_t maxSize, std::vector<CabinetFile> &out) {
    const Error damaged = Error::fail("the cabinet is damaged or cut short");
    if (file.size() < kHeaderSize || readLE32(file.data()) != 0x4643534d) // "MSCF"
        return Error::fail("isn't a cabinet");
    const size_t folders = readLE16(&file[26]);
    const size_t files = readLE16(&file[28]);
    const uint16_t flags = readLE16(&file[30]);
    if (flags & kInSet)
        return Error::fail("the cabinet is one of several");
    size_t at = kHeaderSize;
    Reserve reserve;
    if (flags & kHasReserve) {
        if (file.size() < at + 4)
            return damaged;
        reserve = {file[at + 2], file[at + 3]};
        at += 4 + readLE16(&file[at]);
    }
    const size_t folderSize = kFolderSize + reserve.folder;
    if (at > file.size() || (file.size() - at) / folderSize < folders)
        return damaged;

    std::vector<std::vector<uint8_t>> streams(folders);
    size_t total = 0;
    for (size_t i = 0; i < folders; ++i, at += folderSize) {
        if (Error err = unpackFolder(file, &file[at], reserve, maxSize - total, streams[i]))
            return err;
        total += streams[i].size();
    }

    at = readLE32(&file[16]);
    size_t taken = 0;
    for (size_t i = 0; i < files; ++i) {
        if (at > file.size() || file.size() - at < kFileSize)
            return damaged;
        const size_t size = readLE32(&file[at]);
        const size_t offset = readLE32(&file[at + 4]);
        const size_t folder = readLE16(&file[at + 8]);
        const auto name = file.begin() + ptrdiff_t(at + kFileSize);
        const auto end = std::find(name, file.end(), uint8_t(0));
        // Files may overlap in a damaged one: together they can't be more than there is.
        if (end == file.end() || folder >= folders || offset > streams[folder].size() ||
            size > streams[folder].size() - offset || size > total - taken)
            return damaged;
        taken += size;
        CabinetFile made;
        made.name.assign(name, end);
        std::replace(made.name.begin(), made.name.end(), '\\', '/');
        const auto from = streams[folder].begin() + ptrdiff_t(offset);
        made.data.assign(from, from + ptrdiff_t(size));
        out.push_back(std::move(made));
        at = size_t(end - file.begin()) + 1;
    }
    return Error::success();
}

} // namespace

Error unpackCabinet(std::span<const uint8_t> file, std::vector<CabinetFile> &out, size_t maxSize) {
    out.clear();
    Error err = unpack(file, maxSize, out);
    if (err)
        out.clear();
    return err;
}

} // namespace reluva
