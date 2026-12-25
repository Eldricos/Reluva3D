// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::odyssey {

/**
 * The tables of chitin.key: the BIFs it lists, and the resource it names
 * in each. See docs/engines/odyssey/games/kotor/formats/key.md.
 */
class KeyFile {
public:
    /** A BIF in the key's list. */
    struct BIF {
        std::string name;    // as stored, from the key's folder: "data\\2da.bif"
        uint32_t size = 0;   // in bytes, as the key gives it
        uint16_t drives = 0; // bit 0 for the install's folder
    };

    /** A resource in the key's list. */
    struct Resource {
        std::string resref; // as stored, in its case
        uint16_t type = 0;
        uint32_t id = 0;

        /** The index in bifs() of the BIF that holds it: the id's top 12 bits. */
        uint32_t bif() const { return id >> 20; }
        /** Its index in that BIF's resource table: the id's low 20 bits. */
        uint32_t index() const { return id & 0xfffff; }
    };

    /**
     * Reads the key. Fails if it's shorter than its header, its signature
     * isn't `KEY ` or its version `V1  `, a table or a BIF's name runs past
     * the end, or a resource's id names a BIF the list hasn't; it then holds
     * nothing.
     */
    Error open(const std::filesystem::path &path);
    /**
     * The same from the key's bytes.
     * @param name What to call it in messages.
     */
    Error parse(const std::vector<uint8_t> &data, const std::string &name);

    /** The BIFs, in the key's order. */
    const std::vector<BIF> &bifs() const { return _bifs; }
    /** The resources, in the key's order. */
    const std::vector<Resource> &resources() const { return _resources; }
    /** When it was built: years since 1900, and days since 1 January. */
    ///@{
    uint32_t buildYear() const { return _buildYear; }
    uint32_t buildDay() const { return _buildDay; }
    ///@}

private:
    Error load(const std::vector<uint8_t> &data, const std::string &name);

    std::vector<BIF> _bifs;
    std::vector<Resource> _resources;
    uint32_t _buildYear = 0;
    uint32_t _buildDay = 0;
};

/**
 * A BIF's header and resource table, without the resources' bytes, which
 * stay in the file. Its resources have no names: the key gives them.
 */
class BIFFile {
public:
    /** A resource in the BIF's table. */
    struct Resource {
        uint32_t id = 0; // the key's id for it
        uint32_t offset = 0;
        uint32_t size = 0;
        uint32_t type = 0;
    };

    /**
     * Reads the header and the table. Fails if the file is shorter than its
     * header, its signature isn't `BIFF` or its version `V1  `, or the table
     * or a resource runs past the end; it then holds nothing.
     */
    Error open(const std::filesystem::path &path);

    /** The resources, in the table's order. */
    const std::vector<Resource> &resources() const { return _resources; }
    /** The header's count of fixed resources: 0 in every BIF, and the program doesn't read it. */
    uint32_t fixedResources() const { return _fixedResources; }
    /** A resource's bytes, from the file; fails if `index` is past the table. */
    Error read(size_t index, std::vector<uint8_t> &out) const;
    /** The file it was opened from. */
    const std::filesystem::path &path() const { return _path; }

private:
    Error load(const std::filesystem::path &path);

    std::filesystem::path _path;
    std::vector<Resource> _resources;
    uint32_t _fixedResources = 0;
};

/**
 * chitin.key's resources, in its BIFs, as one archive. Its names are
 * resourceName()'s, "<resref>.<extension>", matched ignoring case; of two
 * resources with one resref and type (the game's key has none), the first
 * is kept.
 *
 * Only the tables are kept in memory. A BIF's table is read the first time
 * one of its resources is asked for, and each read opens the BIF and seeks
 * into it; a const archive can be read from several threads at once.
 */
class KeyArchive : public Archive {
public:
    /** Reads the key, which names its BIFs from its own folder; see KeyFile::open. */
    Error open(const std::filesystem::path &keyPath);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.generic_string(); }

    /** The key's tables. */
    const KeyFile &key() const { return _key; }
    /** The key's resource of that resref and type, case ignored, or nullptr. */
    const KeyFile::Resource *find(std::string_view resref, uint16_t type) const;
    /**
     * A resource's entry in its BIF's table, reading that table if it's
     * the first time. Fails if the BIF isn't there or won't open, or if the
     * resource's index is past its table.
     */
    Error locate(const KeyFile::Resource &resource, BIFFile::Resource &out) const;
    /** A resource's bytes, from its BIF. */
    Error read(const KeyFile::Resource &resource, std::vector<uint8_t> &out) const;
    /**
     * Where a BIF of the key's list is: its name under the key's folder,
     * found ignoring case, or as it's spelt if there's no such file; empty
     * if the name would reach out of the folder (with a `..`).
     */
    std::filesystem::path bifPath(size_t bif) const;
    /**
     * A BIF's table, read the first time it's asked for, and kept while
     * the archive is.
     * @return nullptr, with `err` set, if it isn't there or won't open.
     */
    const BIFFile *bifFile(size_t bif, Error &err) const;

private:
    std::filesystem::path _path;
    KeyFile _key;
    std::unordered_map<std::string, size_t> _byKey; // resourceKey() -> _key.resources() index
    mutable std::mutex _bifsMutex;                  // guards _bifs while one is read
    mutable std::vector<std::unique_ptr<BIFFile>> _bifs;
};

/** The files' layout, for the tests that build them. */
///@{
constexpr size_t kKeyHeaderSize = 64;
constexpr size_t kKeyBIFSize = 12;
constexpr size_t kKeyResourceSize = 22;
constexpr size_t kBIFHeaderSize = 20;
constexpr size_t kBIFResourceSize = 16;
///@}

} // namespace reluva::odyssey
