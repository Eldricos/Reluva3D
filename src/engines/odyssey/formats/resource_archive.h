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

namespace reluva::odyssey {

/**
 * An archive file whose table gives each resource's resref, type, offset
 * and size: the base of ERFArchive and RIMArchive. Only the table is kept
 * in memory; each read opens the file again, so a const archive can be
 * read from several threads at once.
 *
 * Its names are resourceName()'s, "<resref>.<extension>", matched ignoring
 * case. Of two resources with one resref and type (none of the game's
 * archives has any), the first is kept.
 */
class ResourceArchive : public Archive {
public:
    /** A resource in the archive's table. */
    struct Entry {
        std::string resref; // as stored, in its case
        uint16_t type = 0;
        uint32_t id = 0;     // the table's own number for it
        uint32_t offset = 0; // from the start of the file
        uint32_t size = 0;
    };

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _path.generic_string(); }

    /** Every resource, in the table's order. */
    const std::vector<Entry> &entries() const { return _entries; }
    /** The resource of that resref and type, case ignored, or nullptr. */
    const Entry *find(std::string_view resref, uint16_t type) const;
    /** A resource's bytes, from the file. */
    Error read(const Entry &entry, std::vector<uint8_t> &out) const;

protected:
    /** Empties the table, for a new file at `path`. */
    void reset(const std::filesystem::path &path);
    /** Adds a resource to the table, unless one of its resref and type is there. */
    void add(Entry entry);

private:
    std::filesystem::path _path;
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byKey; // resourceKey() -> _entries index
};

/**
 * `size` bytes of a file from `offset`; fails, naming the file, if it
 * can't be opened or ends sooner.
 */
Error readFileRange(const std::filesystem::path &path, uint64_t offset, size_t size, std::vector<uint8_t> &out);

/** A file's size in bytes; fails, naming it, if it isn't there. */
Error fileSize(const std::filesystem::path &path, uint64_t &out);

/**
 * Four bytes of a signature or version for a message: in quotes when
 * they're printable ("KEY "), else in hex.
 */
std::string signatureText(const uint8_t *p);

} // namespace reluva::odyssey
