// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/formats/packed.h"

#include "common/bytes.h"
#include "common/explode.h"
#include "common/zip.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::noid {

namespace {

constexpr uint16_t kImploded = 6; // the only method the game takes (0a9a:00ce)

} // namespace

bool readPackedHeader(std::span<const uint8_t> data, PackedHeader &header) {
    if (data.size() < PackedHeader::kSize || readLE16(data.data()) != kImploded)
        return false;
    header.method = kImploded;
    header.flags = readLE16(&data[2]);
    header.packedSize = readLE32(&data[4]);
    header.size = readLE32(&data[8]);
    header.crc = readLE32(&data[12]);
    return true;
}

Error unpack(std::span<const uint8_t> data, std::vector<uint8_t> &out) {
    PackedHeader header;
    if (!readPackedHeader(data, header))
        return Error::fail("not packed as the game's files are");
    const auto packed = data.subspan(PackedHeader::kSize);
    if (packed.size() < header.packedSize)
        return Error::fail("cut short");
    const ImplodeKind kind{(header.flags & 2) != 0, (header.flags & 4) != 0}; // by 0a50:0348
    if (explode(packed.data(), header.packedSize, header.size, kind, out) ||
        crc32(out.data(), out.size()) != header.crc)
        return Error::fail("damaged");
    return Error::success();
}

Error unpackBank(std::span<const uint8_t> data, std::vector<std::vector<uint8_t>> &parts) {
    parts.clear();
    const size_t count = data.size() < 2 ? 0 : readLE16(data.data());
    if (count == 0 || data.size() < 2 + count * 2)
        return Error::fail("not a bank of music");
    for (size_t i = 0; i < count; ++i) {
        const size_t start = readLE16(&data[2 + i * 2]);
        std::vector<uint8_t> part;
        if (Error e = unpack(data.subspan(std::min(start, data.size())), part))
            return Error::fail("part " + std::to_string(i) + " is " + e.message);
        parts.push_back(std::move(part));
    }
    return Error::success();
}

} // namespace reluva::noid
