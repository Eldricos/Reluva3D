// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Writes small cabinets, for the tests of what reads them.

#pragma once

#include "common/stream.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** How a made-up cabinet differs from the plainest one. */
struct CabinetOptions {
    uint16_t method = 1;   ///< MSZIP; 0 for none.
    size_t blockSize = 32; ///< Of unpacked data, so that a few bytes take several.
    bool checksums = true;
    bool reserve = false; ///< With bytes of the maker's own in each part.
    uint16_t flags = 0;
};

/** A cabinet of one folder, its blocks stored deflate streams: names, with '\\' between folders, and data. */
inline std::vector<uint8_t> makeCabinet(const std::vector<std::pair<std::string, std::string>> &files,
                                        const CabinetOptions &options = {}) {
    std::string all;
    MemoryWriteStream table;
    for (const auto &[name, data] : files) {
        table.writeUint32LE(uint32_t(data.size()));
        table.writeUint32LE(uint32_t(all.size()));
        table.writeFixedString("", 8); // the folder, the date and time, the attributes
        table.writeFixedString(name, uint32_t(name.size()) + 1);
        all += data;
    }
    const auto sumOf = [](const std::string &bytes, uint32_t sum) {
        for (size_t i = 0; i < bytes.size(); ++i) {
            const size_t left = bytes.size() / 4 * 4 > i ? i % 4 : bytes.size() - 1 - i;
            sum ^= uint32_t(uint8_t(bytes[i])) << (8 * left);
        }
        return sum;
    };
    const uint32_t reserve = options.reserve ? 4 : 0;
    MemoryWriteStream blocks;
    uint16_t count = 0;
    for (size_t at = 0; at < all.size(); at += options.blockSize, ++count) {
        const std::string part = all.substr(at, options.blockSize);
        const auto size = uint16_t(part.size());
        std::string packed = part;
        if (options.method)
            packed = std::string("CK\x01", 3) + char(size & 0xff) + char(size >> 8) + char(~size & 0xff) +
                     char(uint16_t(~size) >> 8) + part;
        std::string head = {char(packed.size() & 0xff), char(packed.size() >> 8), char(size & 0xff), char(size >> 8)};
        head += std::string(reserve, 'r');
        blocks.writeUint32LE(options.checksums ? sumOf(head, sumOf(packed, 0)) : 0);
        blocks.writeString(head + packed);
    }

    const uint32_t start = 36 + (reserve ? 4 + reserve : 0);
    const uint32_t filesAt = start + 8 + reserve;
    const uint32_t blocksAt = filesAt + uint32_t(table.size());
    MemoryWriteStream out;
    out.writeString("MSCF");
    out.writeUint32LE(0);
    out.writeUint32LE(blocksAt + uint32_t(blocks.size()));
    out.writeUint32LE(0);
    out.writeUint32LE(filesAt);
    out.writeUint32LE(0);
    out.writeUint16LE(0x103); // version 1.3
    out.writeUint16LE(1);
    out.writeUint16LE(uint16_t(files.size()));
    out.writeUint16LE(uint16_t(options.flags | (reserve ? 4 : 0)));
    out.writeUint32LE(0);
    if (reserve) {
        out.writeUint16LE(uint16_t(reserve));
        out.writeUint16LE(uint16_t(reserve | reserve << 8));
        out.writeString(std::string(reserve, 'r'));
    }
    out.writeUint32LE(blocksAt);
    out.writeUint16LE(count);
    out.writeUint16LE(options.method);
    out.writeString(std::string(reserve, 'r'));
    out.write(table.data().data(), table.size());
    out.write(blocks.data().data(), blocks.size());
    return out.data();
}

} // namespace reluva::test
