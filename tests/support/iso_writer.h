// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds small ISO 9660 images for tests: a disc's data track holding the
// files given, in 2048-byte sectors or raw 2352-byte mode 1 sectors.

#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A file to put on the disc: its path from the root, '/' between folders. */
struct IsoEntry {
    std::string path;
    std::vector<uint8_t> data;
};

/**
 * A data track with `files` on it, named in capitals with ";1" as a disc
 * has them, each folder in one sector (so a few files to a folder).
 * `raw`: 2352-byte sectors, the data 16 bytes in, as a cue sheet's
 * MODE1/2352 track.
 */
inline std::vector<uint8_t> makeIsoImage(const std::vector<IsoEntry> &files, const std::string &volume,
                                         bool raw = false) {
    constexpr size_t kSector = 2048;
    struct Folder {
        std::vector<std::string> folders;
        std::vector<size_t> files;
        uint32_t sector = 0;
    };
    std::map<std::string, Folder> folders{{"", {}}};
    auto parentOf = [](const std::string &p) {
        const size_t slash = p.find_last_of('/');
        return slash == std::string::npos ? std::string() : p.substr(0, slash);
    };
    for (size_t i = 0; i < files.size(); ++i) {
        std::string folder = parentOf(files[i].path);
        folders[folder].files.push_back(i);
        while (!folder.empty()) {
            const std::string parent = parentOf(folder);
            auto &list = folders[parent].folders;
            if (std::find(list.begin(), list.end(), folder) == list.end())
                list.push_back(folder);
            folders[folder];
            folder = parent;
        }
    }
    // The descriptors at 16 and 17, a sector a folder, then the files.
    uint32_t next = 18;
    for (auto &[name, f] : folders)
        f.sector = next++;
    std::vector<uint32_t> fileSector(files.size());
    for (size_t i = 0; i < files.size(); ++i) {
        fileSector[i] = next;
        next += uint32_t((files[i].data.size() + kSector - 1) / kSector);
    }
    std::vector<uint8_t> image(size_t(next) * kSector);
    auto both32 = [](uint8_t *p, uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            p[i] = uint8_t(v >> (8 * i));
            p[7 - i] = uint8_t(v >> (8 * i));
        }
    };
    auto record = [&](uint8_t *p, uint32_t sector, uint32_t size, bool folder, const std::string &name) {
        const size_t length = (33 + name.size() + 1) & ~size_t(1);
        p[0] = uint8_t(length);
        both32(p + 2, sector);
        both32(p + 10, size);
        p[25] = folder ? 2 : 0;
        p[28] = 1;
        p[31] = 1;
        p[32] = uint8_t(name.size());
        std::copy(name.begin(), name.end(), p + 33);
        return length;
    };
    auto leaf = [](const std::string &p) { return p.substr(p.find_last_of('/') + 1); };
    for (auto &[name, f] : folders) {
        uint8_t *p = &image[size_t(f.sector) * kSector];
        size_t at = record(p, f.sector, kSector, true, std::string(1, '\0'));
        at += record(p + at, folders[parentOf(name)].sector, kSector, true, std::string(1, '\1'));
        for (const std::string &sub : f.folders)
            at += record(p + at, folders[sub].sector, kSector, true, leaf(sub));
        for (size_t i : f.files)
            at += record(p + at, fileSector[i], uint32_t(files[i].data.size()), false, leaf(files[i].path) + ";1");
    }
    for (size_t i = 0; i < files.size(); ++i)
        std::copy(files[i].data.begin(), files[i].data.end(), image.begin() + std::ptrdiff_t(fileSector[i] * kSector));
    uint8_t *pvd = &image[16 * kSector];
    pvd[0] = 1;
    std::copy_n("CD001", 5, pvd + 1);
    pvd[6] = 1;
    std::fill_n(pvd + 40, 32, uint8_t(' '));
    std::copy(volume.begin(), volume.end(), pvd + 40);
    pvd[129] = pvd[130] = 8; // 2048, little- and big-endian logical block size
    record(pvd + 156, folders[""].sector, kSector, true, std::string(1, '\0'));
    uint8_t *end = &image[17 * kSector];
    end[0] = 255;
    std::copy_n("CD001", 5, end + 1);
    end[6] = 1;
    if (!raw)
        return image;
    std::vector<uint8_t> out;
    for (size_t s = 0; s < next; ++s) {
        std::vector<uint8_t> sector(2352);
        std::fill_n(sector.begin() + 1, 10, uint8_t(0xff));
        sector[15] = 1;
        std::copy_n(image.begin() + std::ptrdiff_t(s * kSector), kSector, sector.begin() + 16);
        out.insert(out.end(), sector.begin(), sector.end());
    }
    return out;
}

/**
 * makeIsoImage's track, of 2048-byte sectors, with Joliet's names beside
 * the primary volume's, as a disc mastered for Windows has them. `files`
 * are at the root, named as the primary volume has them ("STARTR~1.MSI");
 * `longNames` names each in turn as Windows shows it ("Star Trek
 * Legacy.msi"), in ASCII.
 */
inline std::vector<uint8_t> makeJolietIsoImage(const std::vector<IsoEntry> &files,
                                               const std::vector<std::string> &longNames, const std::string &volume) {
    constexpr size_t kSector = 2048;
    std::vector<uint8_t> image = makeIsoImage(files, volume);
    const auto le32 = [&](size_t at) {
        return uint32_t(image[at]) | uint32_t(image[at + 1]) << 8 | uint32_t(image[at + 2]) << 16 |
               uint32_t(image[at + 3]) << 24;
    };
    // The primary root's files, in the order written: where each is, and its size.
    std::vector<std::pair<uint32_t, uint32_t>> extents;
    const size_t root = size_t(le32(16 * kSector + 156 + 2)) * kSector;
    for (size_t at = root; at < root + kSector && image[at] != 0; at += image[at])
        if (!(image[at + 25] & 2))
            extents.emplace_back(le32(at + 2), le32(at + 10));

    const uint32_t longRoot = uint32_t(image.size() / kSector);
    image.resize(image.size() + kSector);
    const auto record = [&](uint8_t *p, uint32_t sector, uint32_t size, bool folder, const std::string &name) {
        const size_t length = (33 + name.size() + 1) & ~size_t(1);
        p[0] = uint8_t(length);
        for (int i = 0; i < 4; ++i) {
            p[2 + i] = p[9 - i] = uint8_t(sector >> (8 * i));
            p[10 + i] = p[17 - i] = uint8_t(size >> (8 * i));
        }
        p[25] = folder ? 2 : 0;
        p[28] = 1;
        p[31] = 1;
        p[32] = uint8_t(name.size());
        std::copy(name.begin(), name.end(), p + 33);
        return length;
    };
    uint8_t *p = &image[size_t(longRoot) * kSector];
    size_t at = record(p, longRoot, kSector, true, std::string(1, '\0'));
    at += record(p + at, longRoot, kSector, true, std::string(1, '\1'));
    for (size_t i = 0; i < extents.size() && i < longNames.size(); ++i) {
        std::string ucs2;
        for (const char c : longNames[i] + ";1") {
            ucs2 += '\0';
            ucs2 += c;
        }
        at += record(p + at, extents[i].first, extents[i].second, false, ucs2);
    }
    // Joliet's descriptor, in the terminator's place: a reader stops at
    // the first sector that isn't one, the root folder's.
    uint8_t *joliet = &image[17 * kSector];
    std::copy_n(&image[16 * kSector], kSector, joliet);
    joliet[0] = 2;
    std::copy_n("%/E", 3, joliet + 88);
    record(joliet + 156, longRoot, kSector, true, std::string(1, '\0'));
    return image;
}

} // namespace reluva::test
