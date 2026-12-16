// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows programs and joined bytes, for tests of self-extracting packages
// and of what a host does with a game's program as it loads it.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace reluva::test {

/**
 * A Windows program of two sections, its last ending at `end`, padded to
 * `size`, as the stub of a self-extracting package is.
 */
inline std::vector<uint8_t> program(uint32_t end = 0x600, size_t size = 0) {
    std::vector<uint8_t> out(std::max<size_t>(size, 0x400));
    const auto put32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            out[at + i] = static_cast<uint8_t>(v >> (8 * i));
    };
    out[0] = 'M';
    out[1] = 'Z';
    put32(0x3c, 0x80);
    out[0x80] = 'P';
    out[0x81] = 'E';
    out[0x84] = 0x4c; // x86
    out[0x85] = 0x01;
    out[0x86] = 2;    // sections
    out[0x94] = 0xe0; // optional header size
    // The section table, after the optional header: the second section's data is last.
    const size_t table = 0x80 + 24 + 0xe0;
    put32(table + 16, 0x200);
    put32(table + 20, 0x200);
    put32(table + 40 + 16, end - 0x400);
    put32(table + 40 + 20, 0x400);
    out.resize(std::max<size_t>(out.size(), end));
    return out;
}

/**
 * A program the x86 host can load: one section at 0x401000, its entry
 * point, holding mov eax, 1; ret.
 */
inline std::string tinyProgram() {
    constexpr uint32_t kRaw = 0x400;
    std::string exe(kRaw + 0x200, '\0');
    auto put32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            exe[at + size_t(i)] = char(uint8_t(v >> (8 * i)));
    };
    exe[0] = 'M';
    exe[1] = 'Z';
    put32(0x3c, 0x40);
    std::memcpy(&exe[0x40], "PE\0\0", 4);
    exe[0x44] = char(0x4c); // i386
    exe[0x45] = 0x01;
    exe[0x46] = 1;          // one section
    exe[0x54] = char(0xe0); // the optional header's size
    const size_t opt = 0x58;
    exe[opt] = 0x0b; // PE32
    exe[opt + 1] = 0x01;
    put32(opt + 16, 0x1000);   // the entry point
    put32(opt + 28, 0x400000); // the image base
    put32(opt + 32, 0x1000);
    put32(opt + 36, 0x200);
    put32(opt + 56, 0x2000); // the image's size
    put32(opt + 60, kRaw);   // the headers' size
    const size_t section = opt + 0xe0;
    std::memcpy(&exe[section], ".text", 5);
    put32(section + 8, 0x200);
    put32(section + 12, 0x1000);
    put32(section + 16, 0x200);
    put32(section + 20, kRaw);
    put32(section + 36, 0x60000020); // code, run and read
    const char code[] = {char(0xb8), 1, 0, 0, 0, char(0xc3)};
    std::memcpy(&exe[kRaw], code, sizeof code);
    return exe;
}

inline std::vector<uint8_t> join(std::vector<uint8_t> a, const std::vector<uint8_t> &b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

/** Writes `bytes` to `path`, making its folder, and gives the path back. */
inline std::filesystem::path put(const std::filesystem::path &path, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return path;
}

} // namespace reluva::test
