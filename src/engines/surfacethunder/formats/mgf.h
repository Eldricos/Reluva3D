// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::surfacethunder {

/** One file in an MGF archive. */
struct MgfEntry {
    std::string name;
    uint32_t size = 0;
    uint32_t time = 0;   ///< when it was put in, in seconds since 1970 (UTC)
    uint32_t offset = 0; ///< of its data, from the archive's start
};

/**
 * An MGF archive (`MGFs`), as the game keeps every data file:
 * docs/engines/surfacethunder/formats/mgf.md. The table is read when it's
 * opened, the files as they're read.
 */
class MgfArchive : public Archive {
public:
    /** Reads the archive's table; fails if it isn't an MGF archive, or the table is damaged. */
    Error open(const std::filesystem::path &file);
    /** The same, from the archive's bytes, which are kept. */
    Error openBytes(std::vector<uint8_t> bytes, std::string description);

    /** The files, as the table has them (by name, ignoring case). */
    const std::vector<MgfEntry> &entries() const { return _entries; }
    /** A file's bytes; fails if it can't be read. */
    Error readEntry(const MgfEntry &entry, std::vector<uint8_t> &out) const;

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _description; }

private:
    Error readTable(const std::vector<uint8_t> &head, uint64_t archiveSize);

    std::filesystem::path _file; // empty when opened from bytes
    std::vector<uint8_t> _bytes; // the archive, when opened from bytes
    std::string _description;
    std::vector<MgfEntry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> entry
};

} // namespace reluva::surfacethunder
