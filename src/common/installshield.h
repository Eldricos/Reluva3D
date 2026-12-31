// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/code_page.h"
#include "common/game_disc.h"
#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva {

/** One file of an InstallShield cabinet. */
struct InstallShieldFile {
    std::string path;        ///< its folder and name in UTF-8, '/' between, as installed
    uint64_t size = 0;       ///< unpacked
    uint64_t packedSize = 0; ///< in the volumes, all its parts together
    uint64_t offset = 0;     ///< of its data in its first volume
    uint16_t volume = 0;     ///< which volume its data starts in, from 1
    bool compressed = false;
    bool split = false; ///< its data runs on into the next volume
    bool loose = false; ///< in no volume: a file of its own, on the CD `volume` numbers
    /** Whose data it is: its own index, or the file it shares data with. */
    uint32_t data = 0;
    std::array<uint8_t, 16> md5{}; ///< of the unpacked file
};

/** A file group: the files setup installs together, by index (`first` to `last`). */
struct InstallShieldGroup {
    std::string name;
    uint32_t first = 0;
    uint32_t last = 0;
};

/** One volume (data<n>.cab) found: where, and the files whose data it starts or ends with. */
struct InstallShieldVolume {
    GameDiscFile file;  ///< no path: not found yet
    uint32_t first = 0; ///< the file its data starts with
    uint32_t last = 0;
    uint64_t firstOffset = 0;     ///< where the first file's data is, when it began in the volume before
    uint64_t firstPackedSize = 0; ///< how much of the first file's data is here, then
    uint64_t lastPackedSize = 0;  ///< how much of the last file's data is here, when it runs on
};

/**
 * An InstallShield cabinet, as games' CDs held their files (And Then There
 * Were None's): a header (data1.hdr) listing the files and their groups,
 * and their data in volumes (data1.cab, data2.cab...), on one CD or more.
 * Versions 6 and 7, laid out alike, are read.
 */
struct InstallShieldCabinet {
    std::string name;                     ///< the header's own ("data1.hdr")
    GameDiscFile header;                  ///< where it was read from
    std::vector<InstallShieldFile> files; ///< by index; a file with no name isn't one
    std::vector<InstallShieldGroup> groups;
    std::vector<InstallShieldVolume> volumes; ///< [n] is volume n; [0] unused

    /** Volume n's file name: the header's with n in place of its 1 and .cab ("data3.cab"). */
    std::string volumeName(int n) const;
    /** Whether every volume file `index`'s data is in has been found; never so for a loose one. */
    bool reachable(size_t index) const;
    /** The first file in `group` whose path is `path` (ignoring case), or -1. */
    long find(const InstallShieldGroup &group, std::string_view path) const;
};

/**
 * Reads the header at `name` (data1.hdr) on `disc`, and the volumes
 * beside it; fails if it isn't a cabinet header Reluva reads.
 * @param codePage What its names are written in: that of the Windows it was made on.
 */
Error readInstallShieldCabinet(const GameDisc &disc, const std::string &name, InstallShieldCabinet &out,
                               text::CodePage codePage = text::CodePage::kWestern);
/** Adds the cabinet's volumes found at the top of `disc` (another CD); returns how many weren't found before. */
int findInstallShieldVolumes(InstallShieldCabinet &cabinet, const GameDisc &disc);
/** One file unpacked, its MD5 checked; fails if a volume it needs isn't found, or it's loose. */
Error extractInstallShieldFile(const InstallShieldCabinet &cabinet, size_t index, std::vector<uint8_t> &out);

} // namespace reluva
