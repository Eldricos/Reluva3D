// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reluva::director {

/**
 * The file of a movie or a cast (.dxr, .cxt), as made on Windows: a list of
 * chunks, by a map (docs/engines/director/formats/movies.md).
 */
class MovieFile {
public:
    struct Chunk {
        std::string name;    ///< four letters; empty where the map's record is unused
        uint32_t offset = 0; ///< of its data in the file, past its name and size
        uint32_t size = 0;
    };

    /** Reads the file and its map, and checks that each chunk is where it says, and whole. */
    Error open(const std::filesystem::path &file);

    /** By the number each is known by in the rest of the file. The first is the file itself. */
    const std::vector<Chunk> &chunks() const { return _chunks; }
    /** What a chunk holds, good while the file is open; nothing for a number that isn't a chunk's. */
    std::span<const uint8_t> data(uint32_t chunk) const;
    /** The first chunk of a name; 0, the file itself, if there's none. */
    uint32_t find(const std::string &name) const;
    /** The chunk of a name that belongs to another, a member's media for one; 0 if there's none. */
    uint32_t belonging(uint32_t owner, const std::string &name) const;
    /** Whether it's a cast alone, without a score. */
    bool isCast() const { return _isCast; }

private:
    Error readKeys();

    std::vector<uint8_t> _data;
    std::vector<Chunk> _chunks;
    std::map<std::pair<uint32_t, std::string>, uint32_t> _belonging;
    bool _isCast = false;
};

} // namespace reluva::director
