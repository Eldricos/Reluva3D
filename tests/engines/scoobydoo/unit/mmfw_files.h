// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// MMFW resource files built for Scooby-Doo's unit tests.

#include "engines/scoobydoo/formats/mmfw.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::scoobydoo::testing {

// Writes numbers in one byte order.
struct Writer {
    bool big = true;
    std::vector<uint8_t> out;

    void u16(uint16_t v) {
        out.push_back(uint8_t(big ? v >> 8 : v));
        out.push_back(uint8_t(big ? v : v >> 8));
    }
    void u32(uint32_t v) {
        u16(uint16_t(big ? v >> 16 : v));
        u16(uint16_t(big ? v : v >> 16));
    }
    void bytes(const std::string &s, size_t size) {
        for (size_t i = 0; i < size; i++)
            out.push_back(i < s.size() ? uint8_t(s[i]) : 0);
    }
};

struct Entry {
    std::string name;
    std::vector<uint8_t> data;
    uint32_t time = 0;
};

// A file of `kind` with `entries`, laid out as the game's are, and its
// checksum right unless `breakChecksum`. The kind's own table is
// `kindTable`, or only its version, 12; its number at 0x18 `number`.
inline std::vector<uint8_t> makeFile(const std::string &tag, bool big, bool named, const std::vector<Entry> &entries,
                                     bool breakChecksum = false, const std::vector<uint8_t> &kindTable = {0, 12},
                                     uint16_t number = 10000) {
    Writer w;
    w.big = big;
    w.bytes(tag, 16);
    w.bytes(big ? "MM" : "II", 2);
    w.u16(3);
    w.u32(0); // the checksum, below
    w.u16(number);
    w.u32(0x2e0f2ac1);
    w.u32(0x2e0f2ac2);
    w.u16(uint16_t(entries.size()));
    const size_t tables = (entries.size() + 1) * 4 + (named ? 2 + entries.size() * 36 : 0) + kindTable.size();
    uint32_t at = uint32_t(0x24 + tables);
    for (const Entry &e : entries) {
        w.u32(at);
        at += uint32_t(e.data.size());
    }
    w.u32(at);
    if (named) {
        w.u16(0);
        for (const Entry &e : entries)
            w.bytes(e.name, 32);
        for (const Entry &e : entries)
            w.u32(e.time);
    }
    w.out.insert(w.out.end(), kindTable.begin(), kindTable.end());
    for (const Entry &e : entries)
        w.out.insert(w.out.end(), e.data.begin(), e.data.end());
    const uint32_t crc = mmfwCrc(0, w.out.data() + 0x18, w.out.size() - 0x18) ^ (breakChecksum ? 1 : 0);
    for (int i = 0; i < 4; i++)
        w.out[0x14 + i] = uint8_t(big ? crc >> (24 - 8 * i) : crc >> (8 * i));
    return w.out;
}

} // namespace reluva::scoobydoo::testing
