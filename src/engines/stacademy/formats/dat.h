// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::stacademy {

/**
 * One of the game's archives, `data.dat` or `music.dat`
 * (docs/engines/stacademy/formats/dat.md): named folders of files, most of
 * them packed. Opened from disk, it reads each file as it's asked for.
 */
class DatArchive : public Archive {
public:
    /** Reads the archive's folders. Fails if it isn't one, or lists a file that isn't in it. */
    Error open(const std::filesystem::path &path);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.generic_string(); }

private:
    struct Entry {
        std::string name;
        uint32_t offset;
        uint32_t size;
        uint32_t stored; ///< Its bytes in the archive.
        bool packed;
    };

    std::filesystem::path _path;
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byName; ///< By normalizeArchiveName().
};

/**
 * Unpacks a packed file's blocks.
 * @param size How long it is unpacked, as the archive says; another length is an error.
 */
Error unpackDat(const uint8_t *data, size_t dataSize, size_t size, std::vector<uint8_t> &out);

} // namespace reluva::stacademy
