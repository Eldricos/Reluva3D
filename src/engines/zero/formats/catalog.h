// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/ucfb.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::zero {

/** A chunk at the top of a file, or of a nested level in it. */
struct CatalogEntry {
    uint32_t tag = 0;
    std::string name;    ///< Its own, or empty where it's kept hashed.
    size_t file = 0;     ///< Its file's index.
    uint64_t offset = 0; ///< Of its data, in the file.
    uint32_t size = 0;
    uint32_t level = 0; ///< The nested level's name, hashed; 0 in the file's own.
    uint32_t hash = 0;  ///< Its name's (hashName); 0 without one.
};

/** A chunk's bytes read from its file, and the chunk they are. */
struct LoadedChunk {
    std::vector<uint8_t> bytes;
    uint32_t tag = 0;

    /** The chunk; it lasts as long as this does. */
    UcfbChunk chunk() const { return {tag, bytes.data(), bytes.size()}; }
};

/**
 * What a game's `.lvl` files hold, by kind and name. Only the chunks'
 * headers and names are read to make it, so it's quick for a gigabyte of
 * files; the chunks are read as they're asked for.
 */
class Catalog {
public:
    /**
     * Lists every `.lvl` file below `dir`. Files that can't be read go in
     * problems(), and what they hold up to there is listed.
     */
    Error open(const std::filesystem::path &dir);

    /** The folder given. */
    const std::filesystem::path &folder() const { return _dir; }
    /** The files, as paths below it. */
    const std::vector<std::string> &files() const { return _files; }
    /** Everything in them, in the files' order. */
    const std::vector<CatalogEntry> &entries() const { return _entries; }
    /** What went wrong, a line each. */
    const std::vector<std::string> &problems() const { return _problems; }

    /**
     * The chunk of a kind and name, any case; null without one. Names are
     * used again in other files, often for the same thing: the one in
     * `file` comes first, then one in its folder, then any.
     */
    const CatalogEntry *find(uint32_t tag, const std::string &name, size_t file) const;
    /** The same by its name's hash (hashName), as settings have it. */
    const CatalogEntry *findHashed(uint32_t tag, uint32_t name, size_t file) const;
    /** Reads a chunk's bytes. */
    Error load(const CatalogEntry &entry, LoadedChunk &out) const;

private:
    void scan(size_t file);
    template<typename Range>
    const CatalogEntry *nearest(const Range &range, size_t file) const;

    std::filesystem::path _dir;
    std::vector<std::string> _files;
    std::vector<CatalogEntry> _entries;
    std::vector<std::string> _problems;
    std::multimap<std::pair<uint32_t, std::string>, size_t> _byName; // the names in lower case
    std::multimap<std::pair<uint32_t, uint32_t>, size_t> _byHash;
};

} // namespace reluva::zero
