// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds small assets.007 archives for James Bond 007: Nightfire's tests,
// laid out as docs/engines/nightfire/formats/assets.md describes, with
// made-up files.

#pragma once

#include "common/md5.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::nightfire::test {

/** A file to put in the archive. */
struct ArchiveFile {
    std::string name;
    std::vector<uint8_t> data; // unpacked
    bool compressed = false;   // stored as a zlib stream
};

/** A folder, its files before its subfolders, as the directory has them. */
struct ArchiveFolder {
    std::string name;
    std::vector<ArchiveFile> files;
    std::vector<ArchiveFolder> folders;
};

/** A string's bytes, without a terminating 0. */
inline std::vector<uint8_t> bytesOf(const std::string &s) {
    return {s.begin(), s.end()};
}

/**
 * `data` as a zlib stream (RFC 1950) of stored deflate blocks: valid for
 * any inflater, though bigger than `data`.
 */
inline std::vector<uint8_t> zlibStored(const std::vector<uint8_t> &data) {
    std::vector<uint8_t> out = {0x78, 0x9c}; // the header every compressed retail entry has
    size_t at = 0;
    do {
        const size_t length = std::min<size_t>(data.size() - at, 0xffff);
        const bool last = at + length == data.size();
        out.push_back(last ? 1 : 0); // BFINAL, and block type 0: stored
        out.push_back(uint8_t(length));
        out.push_back(uint8_t(length >> 8));
        out.push_back(uint8_t(~length));
        out.push_back(uint8_t(~length >> 8));
        out.insert(out.end(), data.begin() + std::ptrdiff_t(at), data.begin() + std::ptrdiff_t(at + length));
        at += length;
    } while (at < data.size());
    uint32_t a = 1;
    uint32_t b = 0;
    for (uint8_t v : data) {
        a = (a + v) % 65521;
        b = (b + a) % 65521;
    }
    const uint32_t adler = b << 16 | a;
    for (int shift = 24; shift >= 0; shift -= 8)
        out.push_back(uint8_t(adler >> shift));
    return out;
}

/** Where things are in an archive buildArchive made, for tests that damage it. */
struct ArchiveLayout {
    size_t directoryEnd = 0;
    std::vector<size_t> nameAt; // each file's name length field, in the directory's order
};

/** A whole archive of `root` (whose name is the root's, ROOT in the game's). */
inline std::vector<uint8_t> buildArchive(const ArchiveFolder &root, ArchiveLayout *layout = nullptr) {
    std::vector<uint8_t> out;
    std::vector<uint8_t> data;
    auto put32 = [&](uint32_t x) {
        for (int shift = 0; shift < 32; shift += 8)
            out.push_back(uint8_t(x >> shift));
    };
    auto putName = [&](const std::string &name) {
        put32(uint32_t(name.size()));
        out.insert(out.end(), name.begin(), name.end());
    };
    put32(1);
    put32(3);
    auto folder = [&](const ArchiveFolder &f, auto &self) -> void {
        putName(f.name);
        put32(uint32_t(f.folders.size()));
        uint32_t pool = 0;
        for (const ArchiveFile &file : f.files)
            pool += uint32_t(file.name.size()) + 1;
        put32(pool);
        for (const ArchiveFile &file : f.files) {
            if (layout)
                layout->nameAt.push_back(out.size());
            putName(file.name);
            const std::vector<uint8_t> stored = file.compressed ? zlibStored(file.data) : file.data;
            out.push_back(file.compressed ? 1 : 0);
            put32(uint32_t(file.data.size()));
            put32(uint32_t(stored.size()));
            data.insert(data.end(), stored.begin(), stored.end());
        }
        put32(0);
        for (const ArchiveFolder &child : f.folders)
            self(child, self);
    };
    folder(root, folder);
    if (layout)
        layout->directoryEnd = out.size();
    Md5 md5;
    md5.update(out.data() + 8, out.size() - 8);
    const auto digest = md5.digest();
    out.insert(out.end(), data.begin(), data.end());
    put32(16);
    out.insert(out.end(), digest.begin(), digest.end());
    return out;
}

} // namespace reluva::nightfire::test
