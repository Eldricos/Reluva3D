// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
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

    /** Reads the map, and checks that each chunk is where it says, and whole. */
    Error open(const std::filesystem::path &file);

    /** By the number each is known by in the rest of the file. The first is the file itself. */
    const std::vector<Chunk> &chunks() const { return _chunks; }
    /** Whether it's a cast alone, without a score. */
    bool isCast() const { return _isCast; }

private:
    std::vector<Chunk> _chunks;
    bool _isCast = false;
};

} // namespace reluva::director
