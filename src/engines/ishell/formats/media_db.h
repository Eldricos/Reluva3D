// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::ishell {

/**
 * The archive of a title's documents (docs/engines/ishell/games/crystalkey/formats/mediadb.md):
 * MEDIADB.IN1 names what MEDIADB.DBB holds.
 */
class MediaDb {
public:
    /** A document in the archive. */
    struct Entry {
        std::string name; ///< In capitals, as stored, without its folder.
        uint32_t offset = 0;
        uint32_t size = 0;
    };

    /** Reads the index and the data of the folder's archive. */
    Error open(const std::filesystem::path &folder);
    /** Reads an archive from its two files' bytes. */
    Error parse(const std::vector<uint8_t> &index, std::vector<uint8_t> data);

    /** The documents, in the index's order. */
    const std::vector<Entry> &entries() const { return _entries; }
    /** A document by its name, in any case; false without one. */
    bool read(const std::string &name, std::string &out) const;

private:
    std::vector<uint8_t> _data;
    std::vector<Entry> _entries;
};

} // namespace reluva::ishell
