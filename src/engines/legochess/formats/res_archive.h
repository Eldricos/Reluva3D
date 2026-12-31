// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::legochess {

/**
 * One of the game's three archives, pirates.res, western.res and
 * tutorial.res (docs/engines/legochess/formats/res.md). Names are paths
 * from its root: "western/kingvqueen/cut.cam".
 */
class ResArchive : public Archive {
public:
    /** Reads the directory, checking it whole; the files' bytes are read as they're asked for. */
    Error open(const std::filesystem::path &path);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.generic_string(); }

    /** A file in the archive, in the directory's order. */
    struct Entry {
        std::string name;
        uint32_t offset = 0; // from the archive's start
        uint32_t size = 0;
    };
    /** Every file, in the directory's order; several may share their bytes. */
    const std::vector<Entry> &entries() const { return _entries; }

private:
    std::filesystem::path _path;
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> entry
};

} // namespace reluva::legochess
