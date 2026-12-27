// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds small compound files for tests, laid out as Microsoft's [MS-CFB]
// has them: version 3 or 4, streams in the mini stream below 4,096 bytes,
// storages one level down.

#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::test {

/** A stream or a storage to put in a compound file. */
struct CompoundEntry {
    std::u16string name;
    std::vector<uint8_t> data;
    bool storage = false;
    /** The storage it's in, by name: empty for the root. */
    std::u16string parent;
};

/** How to lay the file out. */
struct CompoundLayout {
    int version = 3;
    /** At least this many FAT sectors, free entries filling them: over 109 needs DIFAT sectors. */
    size_t fatSectors = 0;
    /** Cuts the file where its last stream's data ends, as some writers leave it. */
    bool trimEnd = false;
    /** Sets a version 3 file's sizes' high halves, which [MS-CFB] says readers must ignore. */
    bool sizeHighBits = false;
};

namespace detail {

inline void put16(std::vector<uint8_t> &b, size_t at, uint32_t v) {
    b[at] = uint8_t(v);
    b[at + 1] = uint8_t(v >> 8);
}

inline void put32(std::vector<uint8_t> &b, size_t at, uint32_t v) {
    put16(b, at, v & 0xffff);
    put16(b, at + 2, v >> 16);
}

} // namespace detail

/** The compound file holding `entries`, given in the order their directory entries are written. */
inline std::vector<uint8_t> makeCompoundFile(const std::vector<CompoundEntry> &entries, CompoundLayout layout = {}) {
    using detail::put16;
    using detail::put32;
    constexpr uint32_t kEnd = 0xfffffffe;
    constexpr uint32_t kFree = 0xffffffff;
    constexpr uint32_t kFatSector = 0xfffffffd;
    constexpr uint32_t kDifatSector = 0xfffffffc;
    constexpr size_t kCutoff = 4096;
    constexpr size_t kMini = 64;
    const size_t sector = layout.version == 4 ? 4096 : 512;
    const size_t perSector = sector / 4;
    const auto sectorsFor = [](size_t bytes, size_t unit) { return (bytes + unit - 1) / unit; };

    // The mini stream: each small stream in whole mini sectors.
    std::vector<uint8_t> mini;
    std::vector<uint32_t> start(entries.size(), kEnd);
    std::vector<uint32_t> miniFat;
    for (size_t i = 0; i < entries.size(); ++i) {
        const CompoundEntry &e = entries[i];
        if (e.storage || e.data.size() >= kCutoff || e.data.empty())
            continue;
        start[i] = uint32_t(mini.size() / kMini);
        const size_t n = sectorsFor(e.data.size(), kMini);
        for (size_t s = 0; s < n; ++s)
            miniFat.push_back(s + 1 == n ? kEnd : uint32_t(start[i] + s + 1));
        mini.insert(mini.end(), e.data.begin(), e.data.end());
        mini.resize(mini.size() + (kMini - mini.size() % kMini) % kMini);
    }
    const size_t dirSectors = sectorsFor((entries.size() + 1) * 128, sector);
    const size_t miniFatSectors = sectorsFor(miniFat.size() * 4, sector);
    const size_t miniSectors = sectorsFor(mini.size(), sector);
    size_t bigSectors = 0;
    for (const CompoundEntry &e : entries)
        if (!e.storage && e.data.size() >= kCutoff)
            bigSectors += sectorsFor(e.data.size(), sector);
    const size_t data = miniSectors + dirSectors + miniFatSectors + bigSectors;
    size_t fat = std::max<size_t>(layout.fatSectors, 1);
    size_t difat = 0;
    for (;;) {
        const size_t needFat = std::max(layout.fatSectors, sectorsFor(data + fat + difat, perSector));
        const size_t needDifat = needFat > 109 ? sectorsFor(needFat - 109, perSector - 1) : 0;
        if (needFat == fat && needDifat == difat)
            break;
        fat = needFat;
        difat = needDifat;
    }

    // Sectors in order: the mini stream, the directory, the mini FAT, the
    // FAT, the DIFAT, then the large streams, so that the file ends with one.
    std::vector<uint32_t> table(fat * perSector, kFree);
    uint32_t next = 0;
    const auto run = [&](size_t count) {
        const uint32_t first = count ? next : kEnd;
        for (size_t s = 0; s < count; ++s, ++next)
            table[next] = s + 1 == count ? kEnd : next + 1;
        return first;
    };
    const uint32_t miniStart = run(miniSectors);
    const uint32_t dirStart = run(dirSectors);
    const uint32_t miniFatStart = run(miniFatSectors);
    const uint32_t fatStart = next;
    for (size_t s = 0; s < fat; ++s)
        table[next++] = kFatSector;
    const uint32_t difatStart = difat ? next : kEnd;
    for (size_t s = 0; s < difat; ++s)
        table[next++] = kDifatSector;
    for (size_t i = 0; i < entries.size(); ++i)
        if (!entries[i].storage && entries[i].data.size() >= kCutoff)
            start[i] = run(sectorsFor(entries[i].data.size(), sector));

    std::vector<uint8_t> out(sector * (1 + next), 0);
    const auto at = [&](uint32_t s) { return (size_t(s) + 1) * sector; };
    std::copy(mini.begin(), mini.end(), out.begin() + std::ptrdiff_t(at(miniStart == kEnd ? 0 : miniStart)));
    for (size_t i = 0; i < miniFat.size(); ++i)
        put32(out, at(miniFatStart) + i * 4, miniFat[i]);
    for (size_t i = 0; i < table.size(); ++i) {
        const size_t s = i / perSector;
        // Past the 109 the header lists, the DIFAT sectors list them.
        put32(out, at(uint32_t(fatStart + s)) + (i % perSector) * 4, table[i]);
    }
    for (size_t s = 109; s < fat; ++s) {
        const size_t d = (s - 109) / (perSector - 1);
        put32(out, at(uint32_t(difatStart + d)) + ((s - 109) % (perSector - 1)) * 4, uint32_t(fatStart + s));
    }
    for (size_t d = 0; d < difat; ++d) {
        const size_t base = at(uint32_t(difatStart + d));
        for (size_t i = 0; i < perSector - 1; ++i)
            if (109 + d * (perSector - 1) + i >= fat)
                put32(out, base + i * 4, kFree);
        put32(out, base + (perSector - 1) * 4, d + 1 < difat ? uint32_t(difatStart + d + 1) : kEnd);
    }
    for (size_t i = 0; i < entries.size(); ++i)
        if (start[i] != kEnd && !entries[i].storage && entries[i].data.size() >= kCutoff)
            std::copy(entries[i].data.begin(), entries[i].data.end(), out.begin() + std::ptrdiff_t(at(start[i])));

    // The directory: each storage's children, by length then name, as a
    // chain of right siblings below it.
    const auto less = [&](size_t a, size_t b) {
        const std::u16string &x = entries[a].name;
        const std::u16string &y = entries[b].name;
        if (x.size() != y.size())
            return x.size() < y.size();
        for (size_t i = 0; i < x.size(); ++i) {
            const auto up = [](char16_t c) { return c >= u'a' && c <= u'z' ? char16_t(c - 32) : c; };
            if (up(x[i]) != up(y[i]))
                return up(x[i]) < up(y[i]);
        }
        return false;
    };
    const auto entry = [&](size_t id) { return at(dirStart) + id * 128; };
    const auto children = [&](const std::u16string &parent) {
        std::vector<size_t> list;
        for (size_t i = 0; i < entries.size(); ++i)
            if (entries[i].parent == parent)
                list.push_back(i);
        std::stable_sort(list.begin(), list.end(), less);
        return list;
    };
    const auto link = [&](size_t dirEntry, const std::u16string &parent) {
        const std::vector<size_t> list = children(parent);
        put32(out, entry(dirEntry) + 76, list.empty() ? kFree : uint32_t(list.front() + 1));
        for (size_t k = 0; k < list.size(); ++k)
            put32(out, entry(list[k] + 1) + 72, k + 1 < list.size() ? uint32_t(list[k + 1] + 1) : kFree);
    };
    const auto name = [&](size_t dirEntry, const std::u16string &n) {
        for (size_t i = 0; i < n.size(); ++i)
            put16(out, entry(dirEntry) + i * 2, n[i]);
        put16(out, entry(dirEntry) + 64, uint32_t((n.size() + 1) * 2));
    };
    name(0, u"Root Entry");
    out[entry(0) + 66] = 5;
    put32(out, entry(0) + 68, kFree);
    put32(out, entry(0) + 72, kFree);
    put32(out, entry(0) + 116, miniStart);
    put32(out, entry(0) + 120, uint32_t(mini.size()));
    link(0, u"");
    for (size_t i = 0; i < entries.size(); ++i) {
        const size_t d = i + 1;
        name(d, entries[i].name);
        out[entry(d) + 66] = entries[i].storage ? 1 : 2;
        out[entry(d) + 67] = 1;
        put32(out, entry(d) + 68, kFree);
        if (entries[i].storage) {
            link(d, entries[i].name);
        } else {
            put32(out, entry(d) + 76, kFree);
            put32(out, entry(d) + 116, start[i]);
            put32(out, entry(d) + 120, uint32_t(entries[i].data.size()));
            if (layout.sizeHighBits && layout.version == 3)
                put32(out, entry(d) + 124, 0xdeadbeef);
        }
    }
    for (size_t d = entries.size() + 1; d < dirSectors * sector / 128; ++d) {
        put32(out, entry(d) + 68, kFree);
        put32(out, entry(d) + 72, kFree);
        put32(out, entry(d) + 76, kFree);
    }

    const uint8_t signature[8] = {0xd0, 0xcf, 0x11, 0xe0, 0xa1, 0xb1, 0x1a, 0xe1};
    std::copy(std::begin(signature), std::end(signature), out.begin());
    put16(out, 24, 0x3e);
    put16(out, 26, uint32_t(layout.version));
    put16(out, 28, 0xfffe);
    put16(out, 30, layout.version == 4 ? 12 : 9);
    put16(out, 32, 6);
    put32(out, 40, layout.version == 4 ? uint32_t(dirSectors) : 0);
    put32(out, 44, uint32_t(fat));
    put32(out, 48, dirStart);
    put32(out, 56, kCutoff);
    put32(out, 60, miniFatSectors ? miniFatStart : kEnd);
    put32(out, 64, uint32_t(miniFatSectors));
    put32(out, 68, difatStart);
    put32(out, 72, uint32_t(difat));
    for (size_t i = 0; i < 109; ++i)
        put32(out, 76 + i * 4, i < fat ? uint32_t(fatStart + i) : kFree);
    if (layout.trimEnd && !entries.empty()) {
        const CompoundEntry &last = entries.back();
        if (!last.storage && last.data.size() >= kCutoff)
            out.resize(at(start.back()) + last.data.size());
    }
    return out;
}

} // namespace reluva::test
