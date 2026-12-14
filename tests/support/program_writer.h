// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows programs and joined bytes, for tests of self-extracting packages.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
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
