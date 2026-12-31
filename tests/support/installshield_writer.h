// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds small InstallShield cabinets for tests, laid out as
// docs/common/installshield.md says: a data1.hdr and its volumes, or an
// InstallShield 5 data1.cab. A compressed file's chunks hold stored
// (uncompressed) deflate blocks, so the tests need no compressor.

#pragma once

#include "common/md5.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A file to put in the cabinet. */
struct CabinetFile {
    std::string folder; // "Data\\Sub", or "" for the top
    std::string name;   // "": an entry for no file
    std::vector<uint8_t> data;
    bool compressed = true;
    int volume = 1;
    int linkTo = -1;    // shares this earlier file's data (its own volume number kept, as found)
    bool split = false; // half its packed data in its volume, the rest first in the next
};

/** A file group: the files from index `first` to `last`, both included. */
struct CabinetGroup {
    std::string name;
    uint32_t first;
    uint32_t last;
};

/** The low `bytes` bytes of `x` written at `at`, little endian, `v` grown to hold them. */
inline void putAt(std::vector<uint8_t> &v, size_t at, uint64_t x, int bytes) {
    if (v.size() < at + size_t(bytes))
        v.resize(at + size_t(bytes));
    for (int i = 0; i < bytes; ++i)
        v[at + size_t(i)] = uint8_t(x >> (8 * i));
}

/** Adds `s` and its terminating 0 to `v`; where it starts. */
inline size_t addText(std::vector<uint8_t> &v, const std::string &s) {
    const size_t at = v.size();
    v.insert(v.end(), s.begin(), s.end());
    v.push_back(0);
    return at;
}

/** `data` as a compressed file's chunks of `chunk` bytes, each a 16-bit length and one stored block. */
inline std::vector<uint8_t> cabinetChunks(const std::vector<uint8_t> &data, size_t chunk) {
    std::vector<uint8_t> packed;
    for (size_t at = 0; at < data.size(); at += chunk) {
        const size_t n = std::min(chunk, data.size() - at);
        putAt(packed, packed.size(), n + 5, 2);
        packed.push_back(1);
        putAt(packed, packed.size(), n, 2);
        putAt(packed, packed.size(), n ^ 0xffff, 2);
        packed.insert(packed.end(), data.begin() + long(at), data.begin() + long(at + n));
    }
    return packed;
}

inline std::array<uint8_t, 16> md5Of(const std::vector<uint8_t> &data) {
    Md5 md5;
    md5.update(data.data(), data.size());
    return md5.digest();
}

/**
 * Adds the file groups to `h`, whose cab descriptor is at `cd`, each in
 * its slot of the descriptor's table. `range`: where a group's descriptor
 * has its first and last files.
 */
inline void addGroups(std::vector<uint8_t> &h, size_t cd, const std::vector<CabinetGroup> &groups, size_t range) {
    for (size_t g = 0; g < groups.size(); ++g) {
        const size_t name = addText(h, groups[g].name);
        const size_t desc = h.size();
        putAt(h, desc, name - cd, 4);
        putAt(h, desc + range, groups[g].first, 4);
        putAt(h, desc + range + 4, groups[g].last, 4);
        const size_t entry = h.size();
        putAt(h, entry, name - cd, 4);
        putAt(h, entry + 4, desc - cd, 4);
        putAt(h, entry + 8, 0, 4);
        putAt(h, cd + 0x3e + 4 * (g % 71), entry - cd, 4);
    }
}

/** The folders of `files`, each once. */
inline std::vector<std::string> cabinetFolders(const std::vector<CabinetFile> &files) {
    std::vector<std::string> folders;
    for (const CabinetFile &f : files)
        if (std::find(folders.begin(), folders.end(), f.folder) == folders.end())
            folders.push_back(f.folder);
    return folders;
}

/**
 * Writes data1.hdr in volumeDirs[0], and volume n (`data<n>.cab`) in
 * volumeDirs[n - 1]. Files are in the order of their data in the volumes.
 */
inline void writeCabinet(const std::vector<std::filesystem::path> &volumeDirs, const std::vector<CabinetFile> &files,
                         const std::vector<CabinetGroup> &groups) {
    struct Placed {
        std::vector<uint8_t> packed;
        uint64_t offset = 0;
        std::array<uint8_t, 16> md5{};
    };
    struct Volume {
        std::vector<uint8_t> bytes = std::vector<uint8_t>(0x200, 0);
        uint32_t first = 0xffffffff;
        uint32_t last = 0;
        uint64_t firstOffset = 0;
        uint64_t firstPacked = 0;
        uint64_t lastPacked = 0;
    };
    std::vector<Volume> volumes(volumeDirs.size() + 1);
    std::vector<Placed> placed(files.size());
    for (size_t i = 0; i < files.size(); ++i) {
        const CabinetFile &f = files[i];
        if (f.name.empty() || f.linkTo >= 0)
            continue;
        Placed &p = placed[i];
        p.packed = f.compressed ? cabinetChunks(f.data, 0x8000) : f.data;
        p.md5 = md5Of(f.data);
        Volume &v = volumes[size_t(f.volume)];
        p.offset = v.bytes.size();
        const size_t here = f.split ? p.packed.size() / 2 : p.packed.size();
        v.bytes.insert(v.bytes.end(), p.packed.begin(), p.packed.begin() + long(here));
        v.first = std::min(v.first, uint32_t(i));
        v.last = uint32_t(i);
        if (f.split) {
            v.lastPacked = here;
            Volume &next = volumes[size_t(f.volume) + 1];
            next.first = uint32_t(i);
            next.firstOffset = next.bytes.size();
            next.firstPacked = p.packed.size() - here;
            next.bytes.insert(next.bytes.end(), p.packed.begin() + long(here), p.packed.end());
        }
    }

    // The header: its common header, the cab descriptor at 0x200, the
    // groups after its table of 71, then the file table.
    std::vector<uint8_t> h(0x200 + 0x400, 0);
    const size_t cd = 0x200;
    putAt(h, 0, 0x28635349, 4);
    putAt(h, 4, 0x01007000, 4);
    putAt(h, 12, cd, 4);
    addGroups(h, cd, groups, 0x16);
    const std::vector<std::string> folders = cabinetFolders(files);
    const size_t table = h.size();
    putAt(h, cd + 0x0c, table - cd, 4);
    putAt(h, cd + 0x1c, folders.size(), 4);
    putAt(h, cd + 0x28, files.size(), 4);
    h.resize(table + 4 * folders.size());
    for (size_t k = 0; k < folders.size(); ++k)
        putAt(h, table + 4 * k, addText(h, folders[k]) - table, 4);
    std::vector<size_t> names(files.size());
    for (size_t i = 0; i < files.size(); ++i)
        names[i] = files[i].name.empty() ? 0 : addText(h, files[i].name) - table;
    const size_t entries = h.size();
    putAt(h, cd + 0x2c, entries - table, 4);
    h.resize(entries + 0x57 * files.size(), 0);
    for (size_t i = 0; i < files.size(); ++i) {
        const CabinetFile &f = files[i];
        const size_t e = entries + 0x57 * i;
        const size_t owner = f.linkTo >= 0 ? size_t(f.linkTo) : i;
        const Placed &p = placed[owner];
        const CabinetFile &o = files[owner];
        putAt(h, e, f.name.empty() ? 8 : (o.compressed ? 4 : 0) | (o.split ? 1 : 0), 2);
        putAt(h, e + 2, o.data.size(), 8);
        putAt(h, e + 10, p.packed.size(), 8);
        putAt(h, e + 18, p.offset, 8);
        for (size_t k = 0; k < 16; ++k)
            h[e + 26 + k] = p.md5[k];
        putAt(h, e + 58, names[i], 4);
        putAt(h, e + 62, size_t(std::find(folders.begin(), folders.end(), f.folder) - folders.begin()), 2);
        if (f.linkTo >= 0) {
            putAt(h, e + 76, uint32_t(f.linkTo), 4);
            h[e + 84] = 1;
        }
        putAt(h, e + 85, uint32_t(f.volume), 2);
    }
    writeFile(volumeDirs[0] / "data1.hdr", h);

    for (size_t n = 1; n < volumes.size(); ++n) {
        Volume &v = volumes[n];
        putAt(v.bytes, 0, 0x28635349, 4);
        putAt(v.bytes, 4, 0x01007000, 4);
        putAt(v.bytes, 0x14, 0x200, 4);
        putAt(v.bytes, 0x1c, v.first == 0xffffffff ? 0 : v.first, 4);
        putAt(v.bytes, 0x20, v.last, 4);
        putAt(v.bytes, 0x24, v.firstOffset, 8);
        putAt(v.bytes, 0x34, v.firstPacked, 8);
        putAt(v.bytes, 0x4c, v.lastPacked, 8);
        writeFile(volumeDirs[n - 1] / ("data" + std::to_string(n) + ".cab"), v.bytes);
    }
}

/**
 * An InstallShield 5 data1.cab: its header, then its files' data, in one
 * volume. The descriptor's size leaves out its file table, as found. Every
 * file is in it, whatever its `volume`; `linkTo` isn't used.
 */
inline std::vector<uint8_t> makeCabinet5(const std::vector<CabinetFile> &files,
                                         const std::vector<CabinetGroup> &groups) {
    const size_t cd = 0x200;
    std::vector<uint8_t> h(cd + 0x400, 0);
    putAt(h, 0, 0x28635349, 4);
    putAt(h, 4, 0x01000004, 4);
    putAt(h, 0x0c, cd, 4);
    putAt(h, 0x20, files.empty() ? 0 : files.size() - 1, 4);
    addGroups(h, cd, groups, 0x4c);
    const std::vector<std::string> folders = cabinetFolders(files);
    const size_t table = h.size();
    putAt(h, 0x10, table + 8 - cd, 4);
    putAt(h, cd + 0x0c, table - cd, 4);
    putAt(h, cd + 0x1c, folders.size(), 4);
    putAt(h, cd + 0x28, files.size(), 4);
    h.resize(table + 4 * (folders.size() + files.size()));
    for (size_t k = 0; k < folders.size(); ++k) {
        const size_t name = addText(h, folders[k]);
        putAt(h, table + 4 * k, name - table, 4);
    }
    std::vector<uint8_t> data;
    std::vector<std::pair<size_t, size_t>> offsets; // where each entry's is, and its file's in `data`
    for (size_t i = 0; i < files.size(); ++i) {
        const CabinetFile &f = files[i];
        const std::vector<uint8_t> packed = f.compressed ? cabinetChunks(f.data, 10240) : f.data;
        const size_t name = f.name.empty() ? 0 : addText(h, f.name) - table;
        const size_t e = h.size();
        putAt(h, table + 4 * (folders.size() + i), e - table, 4);
        putAt(h, e, name, 4);
        putAt(h, e + 4, size_t(std::find(folders.begin(), folders.end(), f.folder) - folders.begin()), 4);
        putAt(h, e + 8, f.name.empty() ? 8 : (f.compressed ? 4 : 0) | (f.split ? 1 : 0), 2);
        putAt(h, e + 10, f.data.size(), 4);
        putAt(h, e + 14, packed.size(), 4);
        h.resize(e + 42);
        offsets.emplace_back(e + 38, data.size());
        data.insert(data.end(), packed.begin(), packed.end());
    }
    for (const auto &[entry, offset] : offsets)
        putAt(h, entry, h.size() + offset, 4);
    putAt(h, 0x14, h.size(), 4);
    h.insert(h.end(), data.begin(), data.end());
    return h;
}

} // namespace reluva::test
