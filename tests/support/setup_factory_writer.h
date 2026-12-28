// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"
#include "common/zip.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** Bytes as a PKWARE DCL stream of literals alone. */
inline std::vector<uint8_t> packLiterals(const std::vector<uint8_t> &data) {
    std::vector<uint8_t> out = {0, 4};
    int used = 0;
    const auto bit = [&](int v) {
        if (used++ % 8 == 0)
            out.push_back(0);
        out.back() = uint8_t(out.back() | v << ((used - 1) % 8));
    };
    for (const uint8_t b : data) {
        bit(0);
        for (int i = 0; i < 8; ++i)
            bit(b >> i & 1);
    }
    // The end is a match of length 519: its code's seven 0s, then eight 1s.
    bit(1);
    for (int i = 0; i < 15; ++i)
        bit(i >= 7);
    return out;
}

/** An installer as Setup Factory 5 makes them, of (folder under %AppDir%, name, bytes); every second is stored. */
struct SetupFactoryEntry {
    std::string folder;
    std::string name;
    std::vector<uint8_t> data;
};

/** Builds one, with a file on the CD named last. */
inline std::vector<uint8_t> makeSetupFactory(const std::vector<SetupFactoryEntry> &files) {
    std::vector<uint8_t> list;
    std::vector<uint8_t> packed;
    const auto u16 = [](std::vector<uint8_t> &v, unsigned n) {
        v.push_back(uint8_t(n));
        v.push_back(uint8_t(n >> 8));
    };
    const auto u32 = [&](std::vector<uint8_t> &v, uint32_t n) {
        u16(v, n & 0xffff);
        u16(v, n >> 16);
    };
    const auto text = [](std::vector<uint8_t> &v, const std::string &s) {
        v.push_back(uint8_t(s.size()));
        v.insert(v.end(), s.begin(), s.end());
    };
    const auto bytes = [](std::vector<uint8_t> &v, const std::vector<uint8_t> &b) {
        v.insert(v.end(), b.begin(), b.end());
    };
    const auto gap = [](std::vector<uint8_t> &v, size_t n) { v.resize(v.size() + n); };
    u16(list, unsigned(files.size() + 1));
    u16(list, 0xffff);
    u16(list, 3);
    u16(list, 9);
    const std::string kind = "CFileInfo";
    list.insert(list.end(), kind.begin(), kind.end());
    for (size_t i = 0; i <= files.size(); ++i) {
        const bool onCd = i == files.size();
        const SetupFactoryEntry &f = onCd ? files.front() : files[i];
        const bool stored = i % 2;
        const std::vector<uint8_t> data = stored ? f.data : packLiterals(f.data);
        if (i > 0)
            u16(list, 0x8001);
        text(list, "D:\\Game\\" + f.name);
        text(list, f.name);
        text(list, "D:\\Game");
        text(list, "k");
        text(list, onCd ? "%SrcDrv%" : "");
        u32(list, uint32_t(f.data.size()));
        gap(list, 38);
        text(list, "%AppDir%" + f.folder);
        gap(list, 5);
        text(list, "");
        gap(list, 9);
        text(list, "None");
        gap(list, 21);
        u16(list, 0);
        u32(list, uint32_t(data.size()));
        u32(list, crc32(f.data.data(), f.data.size()));
        list.push_back(stored);
        gap(list, 36);
        if (!onCd)
            bytes(packed, data);
    }

    // A program of one empty section, ending at 0x80.
    std::vector<uint8_t> out(0x80);
    out[0] = 'M';
    out[1] = 'Z';
    out[0x3c] = 0x40;
    out[0x40] = 'P';
    out[0x41] = 'E';
    out[0x46] = 1;
    writeLE32(&out[0x58 + 20], 0x80);
    bytes(out, {0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7});
    const std::vector<uint8_t> packedList = packLiterals(list);
    const std::vector<std::pair<std::string, std::vector<uint8_t>>> own = {{"irsetup.exe", {1, 2, 3}},
                                                                           {"irsetup.dat", packedList}};
    u32(out, uint32_t(own.size()));
    for (const auto &[name, data] : own) {
        std::vector<uint8_t> field(name.begin(), name.end());
        field.resize(16);
        bytes(out, field);
        u32(out, uint32_t(data.size()));
        u32(out, crc32(list.data(), list.size()));
        bytes(out, data);
    }
    bytes(out, packed);
    return out;
}

} // namespace reluva::test
