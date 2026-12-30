// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::nightfire {

/**
 * The game's archive, `bond/assets.007`, as
 * docs/engines/nightfire/formats/assets.md describes. The retail one is
 * 484 MB, so only its directory is kept in memory: a file is read, and
 * inflated if it's compressed, when it's asked for.
 */
class AssetsArchive : public Archive {
public:
    /** One file in the archive. */
    struct Entry {
        std::string name; ///< Its path from the root, '/' between folders, in the archive's spelling.
        bool compressed = false;
        uint32_t size = 0;       ///< Unpacked.
        uint32_t storedSize = 0; ///< In the archive.
        uint64_t offset = 0;     ///< Where its stored bytes start in the file.
    };

    /** Folders nested deeper than this below the root are refused (the retail archive's go 4 deep). */
    static constexpr int kMaxDepth = 32;

    /**
     * Reads the header, the whole directory and the trailer, and checks
     * that they agree: the header, every name and size within bounds, the
     * files' stored sizes filling the space up to the trailer, and the
     * trailer's MD5 of the directory. It doesn't read the files.
     */
    Error open(const std::filesystem::path &path);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    /** A file, unpacked; `name` in any case, with '/' or '\\' between folders. */
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.generic_string(); }

    /** Every file, in the directory's order, which is also the order of their data. */
    const std::vector<Entry> &entries() const { return _entries; }
    /** The entry of a name (matched as normalizeArchiveName does), or nullptr. */
    const Entry *entry(std::string_view name) const;
    /** One entry's file, unpacked, at its size exactly. */
    Error read(const Entry &entry, std::vector<uint8_t> &out) const;

    /** Every folder's path, the root's first as "", in the directory's order. */
    const std::vector<std::string> &folders() const { return _folders; }
    /** How many folders deep it goes below the root. */
    int depth() const { return _depth; }
    /** The MD5 of the directory, which the trailer holds and open() checked. */
    const std::array<uint8_t, 16> &digest() const { return _digest; }

private:
    std::filesystem::path _path;
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> index in _entries; the first of a name
    std::vector<std::string> _folders;
    int _depth = 0;
    std::array<uint8_t, 16> _digest{};
};

} // namespace reluva::nightfire
