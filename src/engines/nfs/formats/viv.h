// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::nfs {

/**
 * A .viv archive (EA's "BIGF"), as docs/engines/nfs/formats/viv.md
 * describes. The archives are small (the largest retail one is about
 * 1.6 MB), so the whole file is kept in memory.
 */
class VivArchive : public Archive {
public:
    /** One file in the archive. */
    struct Entry {
        std::string name; // as stored
        uint32_t offset = 0;
        uint32_t size = 0;
    };

    /**
     * Reads the whole file and its directory; fails if a file in it runs
     * past the end.
     */
    Error open(const std::filesystem::path &path);
    /** The same for an archive already in memory; `name` is for messages. */
    Error open(std::vector<uint8_t> data, std::string name);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override { return _name; }

    /** Every file, in the directory's order. */
    const std::vector<Entry> &entries() const { return _entries; }

private:
    std::string _name;
    std::vector<uint8_t> _data;
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> _entries index
};

/** One file for writeViv. */
struct VivFile {
    std::string name;
    std::span<const uint8_t> bytes;
};

/**
 * A .viv archive holding `files` in that order, laid out as NFS III's
 * are: the first file just after the directory, rounded up to 4, each
 * other on a 4-byte boundary, zeros between. Fails on an empty name, one
 * with a 0 in it, or an archive past 4 GiB.
 */
Error writeViv(const std::vector<VivFile> &files, std::vector<uint8_t> &out);

} // namespace reluva::nfs
