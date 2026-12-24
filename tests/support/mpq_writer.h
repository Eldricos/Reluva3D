// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"
#include "tests/support/setup_factory_writer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A file for makeMpq. */
struct MpqEntry {
    enum class Packing {
        kStored,
        kImploded,   ///< PKWARE's, the whole file marked so.
        kCompressed, ///< The same, each sector marked so.
        kSectors     ///< As `sectors` has them.
    };

    std::string name;
    std::vector<uint8_t> data;
    Packing packing = Packing::kStored;
    bool encrypted = false;
    bool keyByPlace = false;
    uint16_t language = 0;
    std::vector<std::vector<uint8_t>> sectors = {}; ///< For kSectors: each packed, with the byte that says how.
    uint32_t moreFlags = 0;
};

namespace mpq {

inline const std::array<uint32_t, 1280> &numbers() {
    static const std::array<uint32_t, 1280> kNumbers = [] {
        std::array<uint32_t, 1280> table{};
        uint32_t seed = 0x100001;
        for (size_t i = 0; i < 1280; ++i) {
            seed = (seed * 125 + 3) % 0x2aaaab;
            const uint32_t high = seed & 0xffff;
            seed = (seed * 125 + 3) % 0x2aaaab;
            table[i % 5 * 256 + i / 5] = high << 16 | (seed & 0xffff);
        }
        return table;
    }();
    return kNumbers;
}

/** The hash of a name in capitals, with '\\' between folders. */
inline uint32_t hash(const std::string &name, uint32_t kind) {
    uint32_t a = 0x7fed7fed;
    uint32_t b = 0xeeeeeeee;
    for (const char ch : name) {
        a = numbers()[kind * 256 + uint8_t(ch)] ^ (a + b);
        b = uint8_t(ch) + a + b + (b << 5) + 3;
    }
    return a;
}

inline void encrypt(std::vector<uint8_t> &data, uint32_t key) {
    uint32_t running = 0xeeeeeeee;
    for (size_t at = 0; at + 4 <= data.size(); at += 4) {
        running += numbers()[1024 + (key & 0xff)];
        const uint32_t plain = readLE32(&data[at]);
        writeLE32(&data[at], plain ^ (key + running));
        key = ((~key << 21) + 0x11111111) | key >> 11;
        running += plain + (running << 5) + 3;
    }
}

} // namespace mpq

/**
 * An MPQ archive of `files`, whose names are in capitals with '\\' between
 * folders, put after `before` bytes (a whole number of 512) of something else.
 * `slotCount` is how many records its table of names has.
 */
inline std::vector<uint8_t> makeMpq(const std::vector<MpqEntry> &files, size_t before = 0, uint32_t slotCount = 32) {
    constexpr uint32_t kSector = 4096;
    std::vector<uint8_t> body(32);
    std::vector<uint8_t> blocks;
    std::vector<uint8_t> slots(size_t{slotCount} * 16, 0xff);
    const auto add = [](std::vector<uint8_t> &to, uint32_t value) {
        to.resize(to.size() + 4);
        writeLE32(&to[to.size() - 4], value);
    };
    for (size_t i = 0; i < files.size(); ++i) {
        const MpqEntry &file = files[i];
        const uint32_t offset = uint32_t(body.size());
        const size_t folder = file.name.rfind('\\');
        uint32_t key = mpq::hash(folder == std::string::npos ? file.name : file.name.substr(folder + 1), 3);
        if (file.keyByPlace)
            key = (key + offset) ^ uint32_t(file.data.size());
        std::vector<std::vector<uint8_t>> sectors = file.sectors;
        if (file.packing != MpqEntry::Packing::kSectors)
            for (size_t at = 0; at < file.data.size(); at += kSector) {
                const std::vector<uint8_t> plain(file.data.begin() + long(at),
                                                 file.data.begin() +
                                                     long(std::min<size_t>(at + kSector, file.data.size())));
                std::vector<uint8_t> packed = plain;
                if (file.packing != MpqEntry::Packing::kStored) {
                    packed = packLiterals(plain);
                    if (file.packing == MpqEntry::Packing::kCompressed)
                        packed.insert(packed.begin(), 0x08);
                }
                sectors.push_back(std::move(packed));
            }
        uint32_t flags = 0x80000000 | file.moreFlags;
        if (file.packing != MpqEntry::Packing::kStored) {
            flags |= file.packing == MpqEntry::Packing::kImploded ? 0x100 : 0x200;
            std::vector<uint8_t> places;
            uint32_t at = uint32_t(sectors.size() + 1) * 4;
            add(places, at);
            for (const std::vector<uint8_t> &sector : sectors)
                add(places, at += uint32_t(sector.size()));
            if (file.encrypted)
                mpq::encrypt(places, key - 1);
            body.insert(body.end(), places.begin(), places.end());
        }
        if (file.encrypted)
            flags |= 0x10000 | (file.keyByPlace ? 0x20000 : 0);
        for (size_t s = 0; s < sectors.size(); ++s) {
            if (file.encrypted)
                mpq::encrypt(sectors[s], key + uint32_t(s));
            body.insert(body.end(), sectors[s].begin(), sectors[s].end());
        }
        for (const uint32_t value : {offset, uint32_t(body.size()) - offset, uint32_t(file.data.size()), flags})
            add(blocks, value);

        uint32_t slot = mpq::hash(file.name, 0) & (slotCount - 1);
        while (readLE32(&slots[slot * 16 + 12]) != 0xffffffff)
            slot = (slot + 1) & (slotCount - 1);
        writeLE32(&slots[slot * 16], mpq::hash(file.name, 1));
        writeLE32(&slots[slot * 16 + 4], mpq::hash(file.name, 2));
        writeLE32(&slots[slot * 16 + 8], file.language);
        writeLE32(&slots[slot * 16 + 12], uint32_t(i));
    }
    mpq::encrypt(slots, mpq::hash("(HASH TABLE)", 3));
    mpq::encrypt(blocks, mpq::hash("(BLOCK TABLE)", 3));
    const uint32_t slotsAt = uint32_t(body.size());
    body.insert(body.end(), slots.begin(), slots.end());
    const uint32_t blocksAt = uint32_t(body.size());
    body.insert(body.end(), blocks.begin(), blocks.end());
    writeLE32(&body[0], tagLE('M', 'P', 'Q', '\x1a'));
    writeLE32(&body[4], 32);
    writeLE32(&body[8], uint32_t(body.size()));
    writeLE16(&body[14], 3);
    writeLE32(&body[16], slotsAt);
    writeLE32(&body[20], blocksAt);
    writeLE32(&body[24], slotCount);
    writeLE32(&body[28], uint32_t(files.size()));
    body.insert(body.begin(), before, uint8_t('.'));
    return body;
}

} // namespace reluva::test
