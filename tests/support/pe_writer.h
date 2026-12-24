// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Made-up 32-bit Windows programs and libraries for the tests, by
// Microsoft's published PE format: one section, with imports and a little
// code, and no relocations.

#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** What makePe() makes. */
struct PeContents {
    /** Each library's name, and the functions imported from it. */
    std::vector<std::pair<std::string, std::vector<std::string>>> imports;
    uint32_t base = 0x10000000;
    bool library = true;
    std::vector<uint8_t> code = {}; ///< at the entry point; none, and there's no entry point
};

/** The file's bytes: headers, then the section, a page at 0x1000 from the base. */
inline std::vector<uint8_t> makePe(const PeContents &contents) {
    constexpr uint32_t kSection = 0x1000;
    constexpr uint32_t kSize = 0x1000;
    constexpr uint32_t kHeaders = 0x200;
    std::vector<uint8_t> file(kHeaders, 0);
    std::vector<uint8_t> section(kSize, 0);
    const auto put = [](std::vector<uint8_t> &to, size_t at, uint32_t value, int bytes = 4) {
        for (int i = 0; i < bytes; ++i)
            to[at + size_t(i)] = uint8_t(value >> (8 * i));
    };
    // The import directory: a descriptor each and an empty one, then the
    // tables, names and code as they come.
    uint32_t end = 20 * uint32_t(contents.imports.size() + 1);
    const auto string = [&](const std::string &s) {
        const uint32_t at = end;
        std::memcpy(&section[at], s.data(), s.size());
        end += uint32_t(s.size() + 1);
        return kSection + at;
    };
    uint32_t descriptor = 0;
    for (const auto &[dll, names] : contents.imports) {
        const uint32_t lookup = (end + 3) & ~3u;
        const uint32_t addresses = lookup + 4 * uint32_t(names.size() + 1);
        end = addresses + 4 * uint32_t(names.size() + 1);
        put(section, descriptor, kSection + lookup);
        put(section, descriptor + 16, kSection + addresses);
        for (uint32_t i = 0; i < names.size(); ++i) {
            const uint32_t hint = kSection + end;
            end += 2;
            string(names[i]);
            put(section, lookup + 4 * i, hint);
            put(section, addresses + 4 * i, hint);
        }
        put(section, descriptor + 12, string(dll));
        descriptor += 20;
    }

    put(file, 0, 0x5a4d, 2); // "MZ"
    put(file, 0x3c, 0x40);
    put(file, 0x40, 0x4550); // "PE"
    put(file, 0x44, 0x14c, 2);
    put(file, 0x46, 1, 2);
    put(file, 0x54, 0xe0, 2);                              // the optional header's size
    put(file, 0x56, contents.library ? 0x2002 : 0x103, 2); // a program is marked as without relocations
    const size_t optional = 0x58;
    put(file, optional, 0x10b, 2);
    if (!contents.code.empty()) {
        put(file, optional + 16, kSection + end);
        std::memcpy(&section[end], contents.code.data(), contents.code.size());
    }
    put(file, optional + 28, contents.base);
    put(file, optional + 32, 0x1000);
    put(file, optional + 36, kHeaders);
    put(file, optional + 56, kSection + kSize);
    put(file, optional + 60, kHeaders);
    put(file, optional + 92, 16); // how many directories
    if (!contents.imports.empty()) {
        put(file, optional + 104, kSection);
        put(file, optional + 108, descriptor + 20);
    }
    const size_t header = optional + 0xe0;
    put(file, header + 8, kSize);
    put(file, header + 12, kSection);
    put(file, header + 16, kSize);
    put(file, header + 20, kHeaders);
    file.insert(file.end(), section.begin(), section.end());
    return file;
}

} // namespace reluva::test
