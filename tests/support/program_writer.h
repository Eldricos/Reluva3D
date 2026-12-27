// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows programs and joined bytes, for tests of self-extracting packages
// and of what a host does with a game's program as it loads it.

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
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

/**
 * A DLL whose resources are one string table, `table` (its strings
 * numbered from (table - 1) * 16), in US English, at RVA 0x1000: at most
 * 416 bytes of them, two a letter and two a string.
 */
inline std::vector<uint8_t> stringTableProgram(uint32_t table, const std::array<std::u16string, 16> &strings) {
    std::vector<uint8_t> f(0x400, 0);
    auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    };
    f[0] = 'M';
    f[1] = 'Z';
    put32(0x3c, 0x80);
    put32(0x80, 0x00004550);
    put16(0x84, 0x14c);               // i386
    put16(0x86, 1);                   // a section
    put16(0x94, 224);                 // the optional header's size
    put16(0x98, 0x10b);               // PE32
    put32(0x98 + 32, 0x1000);         // section alignment
    put32(0x98 + 36, 0x200);          // file alignment
    put32(0x98 + 56, 0x2000);         // image size
    put32(0x98 + 60, 0x200);          // headers' size
    put32(0x98 + 92, 16);             // data directories
    put32(0x98 + 96 + 2 * 8, 0x1000); // the resource directory
    put32(0x98 + 96 + 2 * 8 + 4, 0x100);
    const size_t sec = 0x98 + 224;
    std::memcpy(&f[sec], ".rsrc", 5);
    put32(sec + 8, 0x200);   // virtual size
    put32(sec + 12, 0x1000); // RVA
    put32(sec + 16, 0x200);  // raw size
    put32(sec + 20, 0x200);  // raw offset
    // The tree: type 6 -> name 34 -> language 1033 -> a data entry.
    const size_t r = 0x200;
    put16(r + 14, 1);
    put32(r + 16, 6);
    put32(r + 20, 0x80000000 | 0x18);
    put16(r + 0x18 + 14, 1);
    put32(r + 0x18 + 16, table);
    put32(r + 0x18 + 20, 0x80000000 | 0x30);
    put16(r + 0x30 + 14, 1);
    put32(r + 0x30 + 16, 1033);
    put32(r + 0x30 + 20, 0x48); // the data entry
    put32(r + 0x48, 0x1060);    // the strings' RVA
    size_t bytes = 0;
    for (const std::u16string &s : strings)
        bytes += 2 + 2 * s.size();
    put32(r + 0x48 + 4, uint32_t(bytes));
    size_t at = r + 0x60;
    for (const std::u16string &s : strings) {
        put16(at, uint32_t(s.size()));
        at += 2;
        for (char16_t c : s) {
            put16(at, c);
            at += 2;
        }
    }
    return f;
}

/**
 * A DLL whose resources are `resources`, by type and number, each in US
 * English, in one section at RVA 0x1000.
 */
inline std::vector<uint8_t>
resourceProgram(const std::map<std::pair<uint32_t, uint32_t>, std::vector<uint8_t>> &resources) {
    std::map<uint32_t, std::vector<std::pair<uint32_t, const std::vector<uint8_t> *>>> types;
    for (const auto &[id, data] : resources)
        types[id.first].emplace_back(id.second, &data);
    // The tree's parts, in order: the root, each type's names, each name's
    // language, the data entries, then the data.
    const size_t root = 16 + 8 * types.size();
    size_t treeEnd = root;
    for (const auto &[type, names] : types)
        treeEnd += 16 + 8 * names.size();
    const size_t languages = treeEnd;
    treeEnd += 24 * resources.size();
    const size_t entries = treeEnd;
    treeEnd += 16 * resources.size();
    size_t size = treeEnd;
    for (const auto &[id, data] : resources)
        size = (size + 3) / 4 * 4 + data.size();
    const auto raw = uint32_t((size + 0x1ff) / 0x200 * 0x200);
    std::vector<uint8_t> f(0x200 + raw, 0);
    auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    };
    f[0] = 'M';
    f[1] = 'Z';
    put32(0x3c, 0x80);
    put32(0x80, 0x00004550);
    put16(0x84, 0x14c);
    put16(0x86, 1);
    put16(0x94, 224);
    put16(0x98, 0x10b);
    put32(0x98 + 32, 0x1000);
    put32(0x98 + 36, 0x200);
    put32(0x98 + 56, 0x1000 + (raw + 0xfff) / 0x1000 * 0x1000);
    put32(0x98 + 60, 0x200);
    put32(0x98 + 92, 16);
    put32(0x98 + 96 + 2 * 8, 0x1000);
    put32(0x98 + 96 + 2 * 8 + 4, uint32_t(size));
    const size_t sec = 0x98 + 224;
    std::memcpy(&f[sec], ".rsrc", 5);
    put32(sec + 8, raw);
    put32(sec + 12, 0x1000);
    put32(sec + 16, raw);
    put32(sec + 20, 0x200);
    const size_t r = 0x200;
    put16(r + 14, uint32_t(types.size()));
    size_t nameDir = root;
    size_t language = languages;
    size_t entry = entries;
    size_t data = treeEnd;
    size_t t = 0;
    for (const auto &[type, names] : types) {
        put32(r + 16 + 8 * t, type);
        put32(r + 20 + 8 * t, 0x80000000 | uint32_t(nameDir));
        put16(r + nameDir + 14, uint32_t(names.size()));
        for (size_t n = 0; n < names.size(); ++n) {
            put32(r + nameDir + 16 + 8 * n, names[n].first);
            put32(r + nameDir + 20 + 8 * n, 0x80000000 | uint32_t(language));
            put16(r + language + 14, 1);
            put32(r + language + 16, 1033);
            put32(r + language + 20, uint32_t(entry));
            data = (data + 3) / 4 * 4;
            put32(r + entry, 0x1000 + uint32_t(data));
            put32(r + entry + 4, uint32_t(names[n].second->size()));
            std::copy(names[n].second->begin(), names[n].second->end(), f.begin() + std::ptrdiff_t(r + data));
            data += names[n].second->size();
            language += 24;
            entry += 16;
        }
        nameDir += 16 + 8 * names.size();
        ++t;
    }
    return f;
}

} // namespace reluva::test
