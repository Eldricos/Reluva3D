// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds small ISO 9660 images for tests: a disc's data track holding the
// files given, in 2048-byte sectors or raw 2352-byte mode 1 sectors, with
// a Joliet tree of long names beside the primary one if asked.

#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::test {

/** A file to put on the disc: its path from the root, '/' between folders. */
struct IsoEntry {
    std::string path;
    std::vector<uint8_t> data;
    std::string longPath = {}; // its path in the Joliet tree, in ASCII; `path` when empty
};

/** The trees of names an image has. */
enum class IsoNames {
    kPrimary, ///< The primary volume's alone.
    kJoliet,  ///< Joliet's too, in a volume of its own, as discs for Windows 95 and later have.
};

/**
 * A data track with `files` on it, named in capitals with ";1" as a disc
 * has them, each folder in one sector (so a few files to a folder).
 * `raw`: 2352-byte sectors, the data 16 bytes in, as a cue sheet's
 * MODE1/2352 track. `names`: with kJoliet, a Joliet volume too, whose
 * tree names each file by its `longPath` and shares its sectors.
 */
inline std::vector<uint8_t> makeIsoImage(const std::vector<IsoEntry> &files, const std::string &volume,
                                         bool raw = false, IsoNames names = IsoNames::kPrimary) {
    constexpr size_t kSector = 2048;
    struct Folder {
        std::vector<std::string> folders;
        std::vector<size_t> files;
        uint32_t sector = 0;
    };
    using Tree = std::map<std::string, Folder>;
    auto parentOf = [](const std::string &p) {
        const size_t slash = p.find_last_of('/');
        return slash == std::string::npos ? std::string() : p.substr(0, slash);
    };
    auto primaryPath = [](const IsoEntry &e) { return e.path; };
    auto longPath = [](const IsoEntry &e) { return e.longPath.empty() ? e.path : e.longPath; };
    auto treeOf = [&](auto pathOf) {
        Tree folders{{"", {}}};
        for (size_t i = 0; i < files.size(); ++i) {
            std::string folder = parentOf(pathOf(files[i]));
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
        return folders;
    };
    const bool joliet = names == IsoNames::kJoliet;
    Tree primary = treeOf(primaryPath);
    Tree jolietTree = joliet ? treeOf(longPath) : Tree{};
    // The descriptors from 16 (the primary, Joliet's, the set's end), a
    // sector a folder, then the files.
    uint32_t next = joliet ? 19 : 18;
    for (auto &[name, f] : primary)
        f.sector = next++;
    for (auto &[name, f] : jolietTree)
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
    // Joliet's names are big-endian UCS-2: an ASCII name's characters each a zero byte and itself.
    auto ucs2 = [](const std::string &name) {
        std::string out;
        for (const char c : name) {
            out.push_back('\0');
            out.push_back(c);
        }
        return out;
    };
    auto plain = [](const std::string &name) { return name; };
    auto leaf = [](const std::string &p) { return p.substr(p.find_last_of('/') + 1); };
    auto writeTree = [&](Tree &folders, auto pathOf, auto nameOf) {
        for (auto &[name, f] : folders) {
            uint8_t *p = &image[size_t(f.sector) * kSector];
            size_t at = record(p, f.sector, kSector, true, std::string(1, '\0'));
            at += record(p + at, folders[parentOf(name)].sector, kSector, true, std::string(1, '\1'));
            for (const std::string &sub : f.folders)
                at += record(p + at, folders[sub].sector, kSector, true, nameOf(leaf(sub)));
            for (size_t i : f.files)
                at += record(p + at, fileSector[i], uint32_t(files[i].data.size()), false,
                             nameOf(leaf(pathOf(files[i])) + ";1"));
        }
    };
    writeTree(primary, primaryPath, plain);
    if (joliet)
        writeTree(jolietTree, longPath, ucs2);
    for (size_t i = 0; i < files.size(); ++i)
        std::copy(files[i].data.begin(), files[i].data.end(), image.begin() + std::ptrdiff_t(fileSector[i] * kSector));
    auto descriptor = [&](uint32_t sector, uint8_t type) {
        uint8_t *d = &image[sector * kSector];
        d[0] = type;
        std::copy_n("CD001", 5, d + 1);
        d[6] = 1;
        return d;
    };
    uint8_t *pvd = descriptor(16, 1);
    std::fill_n(pvd + 40, 32, uint8_t(' '));
    std::copy(volume.begin(), volume.end(), pvd + 40);
    pvd[129] = pvd[130] = 8; // 2048, little- and big-endian logical block size
    record(pvd + 156, primary[""].sector, kSector, true, std::string(1, '\0'));
    if (joliet) {
        uint8_t *svd = descriptor(17, 2);
        // The volume's name in UCS-2 too, padded with its spaces.
        for (size_t i = 0; i < 16; ++i) {
            svd[40 + 2 * i] = 0;
            svd[41 + 2 * i] = uint8_t(i < volume.size() ? volume[i] : ' ');
        }
        // The escape sequence that marks the volume Joliet's: UCS-2 level 3.
        std::copy_n("%/E", 3, svd + 88);
        svd[129] = svd[130] = 8;
        record(svd + 156, jolietTree[""].sector, kSector, true, std::string(1, '\0'));
    }
    descriptor(joliet ? 18 : 17, 255);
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

} // namespace reluva::test
