// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds an InstallShield 11 launcher for tests, as
// docs/common/installshield-launcher.md lays one out: a made-up Windows
// program of one section, its files after it, each obscured.

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A file for a launcher to carry; `flags` other than 6 stores it as it is. */
struct LauncherFile {
    std::string name;
    std::vector<uint8_t> data;
    uint32_t flags = 6;
};

/** A launcher carrying `files`, its program `programSize` bytes (at least 0x400). */
inline std::vector<uint8_t> makeInstallShieldLauncher(const std::vector<LauncherFile> &files,
                                                      size_t programSize = 0x1000) {
    const auto put16 = [](std::vector<uint8_t> &b, size_t at, uint32_t v) {
        b[at] = uint8_t(v);
        b[at + 1] = uint8_t(v >> 8);
    };
    const auto put32 = [&](std::vector<uint8_t> &b, size_t at, uint32_t v) {
        put16(b, at, v & 0xffff);
        put16(b, at + 2, v >> 16);
    };
    std::vector<uint8_t> out(programSize, 0);
    out[0] = 'M';
    out[1] = 'Z';
    put32(out, 0x3c, 0x80);
    out[0x80] = 'P';
    out[0x81] = 'E';
    put16(out, 0x84, 0x14c);
    put16(out, 0x86, 1);    // one section
    put16(out, 0x94, 0xe0); // the optional header's size
    const size_t section = 0x80 + 24 + 0xe0;
    std::copy_n(".text", 5, out.begin() + std::ptrdiff_t(section));
    put32(out, section + 16, uint32_t(programSize - 0x400)); // its bytes in the file
    put32(out, section + 20, 0x400);                         // where they are

    std::vector<uint8_t> header(0x2e, 0);
    const std::string magic = "InstallShield";
    std::copy(magic.begin(), magic.end(), header.begin());
    put16(header, 0x0e, uint32_t(files.size()));
    out.insert(out.end(), header.begin(), header.end());
    for (const LauncherFile &f : files) {
        std::vector<uint8_t> entry(0x138, 0);
        std::copy(f.name.begin(), f.name.end(), entry.begin());
        put32(entry, 260, f.flags);
        put32(entry, 268, uint32_t(f.data.size()));
        out.insert(out.end(), entry.begin(), entry.end());
        std::vector<uint8_t> data = f.data;
        if (f.flags == 6) {
            constexpr std::array<uint8_t, 4> kMix = {0xec, 0xca, 0x79, 0xf8};
            for (size_t i = 0; i < data.size(); ++i) {
                const size_t k = (i % 1024) % f.name.size();
                const auto b = uint8_t(data[i] ^ uint8_t(f.name[k]) ^ kMix[k % 4]);
                data[i] = uint8_t(b << 4 | b >> 4);
            }
        }
        out.insert(out.end(), data.begin(), data.end());
    }
    return out;
}

} // namespace reluva::test
