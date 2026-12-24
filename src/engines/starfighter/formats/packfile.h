// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::starfighter {

/**
 * The directory of a "Europa Packfile": the game's .pak archives, and each
 * model in them (docs/engines/starfighter/formats/pak.md).
 */
class Packfile {
public:
    /** A file in it, stored as it is. */
    struct Entry {
        std::string name;    ///< with its folders, as the packfile spells them
        uint32_t offset = 0; ///< from the packfile's start
        uint32_t size = 0;
        uint32_t time = 0; ///< seconds since 1970
    };

    /** Reads the directory; fails if it's damaged, or a file in it runs past the packfile's end. */
    Error open(const std::filesystem::path &file);
    /** The same from a packfile in memory (a model in a .pak), which is kept. */
    Error open(std::vector<uint8_t> data);
    /** One of its files, whole; from the packfile on the disk, if that's where it was opened. */
    Error read(const Entry &entry, std::vector<uint8_t> &out) const;
    /** In the directory's order. */
    const std::vector<Entry> &entries() const { return _entries; }

private:
    // The directory whose bytes these are, in a packfile of `size` bytes.
    Error readDirectory(const std::vector<uint8_t> &directory, uint64_t size, uint32_t count, bool old);

    std::vector<Entry> _entries;
    std::filesystem::path _file; // empty when it's in memory
    std::vector<uint8_t> _data;
};

} // namespace reluva::starfighter
