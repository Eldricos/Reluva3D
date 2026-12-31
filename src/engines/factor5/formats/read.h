// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/bytes.h"
#include "engines/factor5/formats/data_archive.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// What the readers of the game's files share.

namespace reluva::factor5 {

/** Reads `size` bytes at `offset` of a file. @return Whether they were all there. */
bool readPart(const std::filesystem::path &file, uint64_t offset, size_t size, std::vector<uint8_t> &out);

/** The names of an archive's files. */
std::vector<std::string> entryNames(const std::vector<ArchiveEntry> &entries);

/** Archive::read for an archive that is one file, with its entries by normalized name. */
Error readEntry(const Archive &archive, const std::filesystem::path &file, const std::vector<ArchiveEntry> &entries,
                const std::unordered_map<std::string, size_t> &byName, std::string_view name,
                std::vector<uint8_t> &out);

/** Whether `size` bytes at `at` are inside the data, for any values of them. */
inline bool inside(std::span<const uint8_t> data, uint64_t at, uint64_t size) {
    return at <= data.size() && size <= data.size() - at;
}

/** Text in a field of `size` bytes, up to its first zero; the field must be inside the data. */
std::string readName(std::span<const uint8_t> data, size_t at, size_t size);

/** A little-endian 32-bit float. */
float readFloat(const uint8_t *p);

/** A signed 16-bit number. */
inline int16_t readSigned16(const uint8_t *p) {
    return int16_t(readLE16(p));
}

} // namespace reluva::factor5
