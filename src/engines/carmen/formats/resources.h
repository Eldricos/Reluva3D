// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace reluva::carmen {

/** One of the game's resource files, a .DAT (docs/engines/carmen/formats/dat.md), read whole. */
class ResourceFile {
public:
    /** A resource, and where it is in the file. */
    struct Entry {
        uint16_t id = 0;
        uint32_t offset = 0; // of its first byte, which its checksum's is before
        uint16_t size = 0;
    };

    /** Reads the file, or bytes that are one; fails if any resource doesn't match its checksum. */
    ///@{
    Error open(const std::filesystem::path &path);
    Error parse(std::vector<uint8_t> bytes);
    ///@}

    /** Every resource, in order of id. */
    const std::vector<Entry> &entries() const { return _entries; }
    /** A resource's bytes, good while the file is; none if it isn't there. */
    std::span<const uint8_t> get(uint16_t id) const;

private:
    std::vector<uint8_t> _bytes;
    std::vector<Entry> _entries;
};

} // namespace reluva::carmen
