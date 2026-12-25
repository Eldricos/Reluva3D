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

namespace reluva::odyssey::kotor {

/**
 * A folder's loose files as the game lists them, to search as resources
 * (0x40f060). It lists the folder's top only, once when opened, each file
 * named by a resref and a type made from its name, as
 * `docs/engines/odyssey/games/kotor/formats/resources.md#folders` says.
 *
 * Its names are resourceName()'s, `<resref>.<extension>`, matched ignoring
 * case. Of two files that make one resref and type, the first listed
 * stays.
 */
class GameFolder : public Archive {
public:
    /** A file the folder lists. */
    struct Entry {
        std::string resref; // in lower case, at most 16 characters
        uint16_t type = 0;
        std::filesystem::path file;
    };

    /**
     * Lists a folder. One that isn't there, or an empty path, lists no
     * files, as the program's does.
     */
    void open(const std::filesystem::path &folder);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _folder.generic_string(); }

    /** Every file it took, in the order the folder was listed. */
    const std::vector<Entry> &entries() const { return _entries; }
    /** The file of that resref and type, case ignored, or nullptr. */
    const Entry *find(std::string_view resref, uint16_t type) const;
    /** A file's bytes. */
    Error read(const Entry &entry, std::vector<uint8_t> &out) const;

    /**
     * A file's resref and type as the program makes them from its name. The
     * resref is up to the first `.`, cut to 16 and in lower case
     * (0x406430); the type the three characters after that `.`, looked up
     * in the program's table, case ignored (0x4064e0).
     * @return false for a name the folder leaves out: no `.`, one first,
     *         or an extension the table hasn't.
     */
    static bool resourceOf(std::string_view fileName, std::string &resref, uint16_t &type);

private:
    std::filesystem::path _folder;
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byKey; // resourceKey() -> _entries index
};

} // namespace reluva::odyssey::kotor
