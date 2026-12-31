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

namespace reluva::lithtech {

/**
 * A LithTech archive (.REZ), version 1: a tree of folders in one file
 * (docs/engines/lithtech/games/mgm2/formats/rez.md). Only the folders are
 * read by open(); each file is read from the disk when asked for.
 */
class RezArchive : public Archive {
public:
    /** Reads every folder; fails if one, or a file, isn't all inside the archive. */
    Error open(const std::filesystem::path &path);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.generic_string(); }

private:
    struct Entry {
        std::string name; // from the root, '/' between folders, with its extension
        uint32_t position = 0;
        uint32_t size = 0;
    };

    std::filesystem::path _path;
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> index in _entries
};

} // namespace reluva::lithtech
