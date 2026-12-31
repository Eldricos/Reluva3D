// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::factor5 {

/** One file of either archive, read only when it's asked for. */
struct ArchiveEntry {
    std::string name;
    uint64_t offset = 0; // from the start of the file holding it
    uint32_t size = 0;
};

/**
 * The game's own data, `DATA.HDR` and `DATA.DAT`, as
 * docs/engines/factor5/games/rogue/formats/data-dat.md describes. A file's
 * name begins with its section's ("data/level/lv_0/hmp").
 */
class DataArchive : public Archive {
public:
    /** Reads the sections' directories; `list` is `DATA.HDR`, `data` is `DATA.DAT`. */
    Error open(const std::filesystem::path &list, const std::filesystem::path &data);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.filename().string(); }

    /** Every file, in the directories' order. */
    const std::vector<ArchiveEntry> &entries() const { return _entries; }

private:
    std::filesystem::path _path;
    std::vector<ArchiveEntry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> _entries index
};

/** The archive's layout, for the tests that build one. */
///@{
constexpr size_t kDataSectionSize = 32;
constexpr size_t kDataEntrySize = 32;
constexpr size_t kDataNameSize = 16;
constexpr uint8_t kDataFolder = 0x80;
///@}

} // namespace reluva::factor5
