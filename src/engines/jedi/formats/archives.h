// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::jedi {

/**
 * One of the game's archives, .gob or .lfd: a list of files with where
 * each is. Only the list is kept in memory; each read opens the archive
 * again.
 */
class IndexedArchive : public Archive {
public:
    /** One file in the archive. */
    struct Entry {
        std::string name;
        uint32_t offset = 0;
        uint32_t size = 0;
    };

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.filename().string(); }

    /** Every file, in the archive's order. */
    const std::vector<Entry> &entries() const { return _entries; }

protected:
    /** Forgets what was open and takes `path` as the archive. */
    void reset(const std::filesystem::path &path);
    /** Adds a file; of two with the same name, the first is found. */
    void addEntry(Entry entry);

private:
    std::filesystem::path _path;
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> _entries index
};

/** A .gob archive (docs/engines/jedi/games/darkforces/formats/gob.md). */
class GobArchive : public IndexedArchive {
public:
    /** Reads the index; fails if it, or a file in it, runs past the end. */
    Error open(const std::filesystem::path &path);
};

/**
 * An .lfd archive (docs/engines/jedi/games/darkforces/formats/lfd.md). Its
 * files have a type and a name, and are listed here as "name.TYPE":
 * "logo.FILM".
 */
class LfdArchive : public IndexedArchive {
public:
    /** Walks every file to the archive's end; fails where they and the index disagree. */
    Error open(const std::filesystem::path &path);
};

} // namespace reluva::jedi
