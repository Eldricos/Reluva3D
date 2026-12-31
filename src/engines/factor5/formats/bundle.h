// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/types.h"
#include "engines/factor5/formats/data_archive.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::factor5 {

/**
 * One of the front end's bundles, as
 * docs/engines/factor5/games/rogue/formats/bundle.md describes. Its files
 * have whole paths ("\SCOUNDREL\DATA\FETT\STARTUP.S").
 */
class BundleArchive : public Archive {
public:
    /** Reads the index; fails if it, or a file it says is here, runs past the end. */
    Error open(const std::filesystem::path &path);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.filename().string(); }

    /** Whether it holds its files; else it's only the index of the one that does. */
    bool holdsFiles() const { return _holdsFiles; }
    /** Every file, in the index's order. */
    const std::vector<ArchiveEntry> &entries() const { return _entries; }

private:
    std::filesystem::path _path;
    bool _holdsFiles = false;
    std::vector<ArchiveEntry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> _entries index
};

/** The bundle's layout, for the tests that build one. */
///@{
constexpr size_t kBundleChunkHeader = 8;
constexpr size_t kBundleCount = 10;
constexpr size_t kBundleKey = 14;
constexpr size_t kBundleEntries = 65570;
constexpr size_t kBundleEntrySize = 252;
constexpr size_t kBundleNameSize = 200;
///@}

} // namespace reluva::factor5
