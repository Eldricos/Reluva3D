// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/zip.h"
#include "engines/ikusa/galaxyangel/formats/pak.h"
#include "tests/support/zip_writer.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Writes Galaxy Angel's files for tests, with made-up contents.

namespace reluva::test {

inline void put16(std::vector<uint8_t> &out, uint32_t value) {
    out.push_back(uint8_t(value));
    out.push_back(uint8_t(value >> 8));
}

inline void put32(std::vector<uint8_t> &out, uint32_t value) {
    put16(out, value);
    put16(out, value >> 16);
}

/** The bytes as a compressed entry, in one stored block of deflate's: under 64 KB. */
inline std::vector<uint8_t> packed(const std::vector<uint8_t> &data) {
    std::vector<uint8_t> out = {'Z', '0'};
    for (const uint32_t value : {uint32_t(data.size()), crc32(data.data(), data.size())})
        for (int shift = 24; shift >= 0; shift -= 8)
            out.push_back(uint8_t(value >> shift));
    out.push_back(1);
    put16(out, uint32_t(data.size()));
    put16(out, ~uint32_t(data.size()));
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

/** An archive, `index` and its one volume, of entries by name. */
inline void writePak(const std::filesystem::path &index, const std::map<std::string, std::vector<uint8_t>> &entries) {
    std::map<uint32_t, const std::vector<uint8_t> *> byId;
    for (const auto &[name, data] : entries)
        byId[ikusa::galaxyangel::entryId(name)] = &data;
    std::vector<uint8_t> head = toBytes("IPF ");
    std::vector<uint8_t> volume;
    put32(head, uint32_t(byId.size()));
    for (const auto &[id, data] : byId) {
        put32(head, id);
        put32(head, uint32_t(volume.size()));
        put32(head, uint32_t(data->size()));
        volume.insert(volume.end(), data->begin(), data->end());
    }
    const auto write = [](const std::filesystem::path &path, const std::vector<uint8_t> &data) {
        std::ofstream(path, std::ios::binary)
            .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    };
    std::filesystem::path first = index;
    write(index, head);
    write(first.replace_extension(".p00"), volume);
}

/** A table's sections: names, and their values by a number or, starting with a letter, a name. */
using TableText = std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>>;

/** A table of Shift-JIS text. */
inline std::vector<uint8_t> makeTable(const TableText &sections) {
    using ikusa::galaxyangel::nameHash;
    std::vector<uint8_t> strings;
    const auto string = [&](const std::string &s) {
        const uint32_t at = uint32_t(strings.size());
        strings.insert(strings.end(), s.begin(), s.end());
        strings.push_back(0);
        return at;
    };
    std::vector<uint8_t> out = toBytes("IIDX");
    std::vector<uint8_t> values;
    uint32_t count = 0;
    put32(out, uint32_t(sections.size()));
    for (const auto &[section, pairs] : sections) {
        put32(out, nameHash(section));
        put32(out, string(section));
        for (const auto &[key, text] : pairs) {
            const bool named = key[0] < '0' || key[0] > '9';
            const uint32_t number = named ? 0xffffffff : uint32_t(std::stoul(key));
            put32(values, nameHash(section));
            put32(values, named ? nameHash(key) | 0x80000000 : number);
            put32(values, number);
            put32(values, named ? string(key) : 0);
            put32(values, string(text));
            put32(values, 0);
            ++count;
        }
    }
    put32(out, count);
    out.insert(out.end(), values.begin(), values.end());
    put32(out, uint32_t(strings.size()));
    out.insert(out.end(), strings.begin(), strings.end());
    return out;
}

} // namespace reluva::test
