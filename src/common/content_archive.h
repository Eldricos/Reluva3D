// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva {

/** What a package's first bytes say it is. */
enum class ContentArchiveFormat {
    kOther, ///< a .zip, or not a package; ZipArchive says which
    k7Zip,
    kRar,   ///< RAR 1.5 to 4, or RAR 5
    kNsis,  ///< an NSIS installer; the offset is its firstheader's
    kInno,  ///< an Inno Setup installer; the offset is its offset table's
    kEaCar, ///< an EA car installer for Need for Speed III; the offset is its table's
    /**
     * A Windows program with no 7-Zip, RAR, NSIS, Inno Setup or EA car package: one
     * with a .zip at its end is a self-extracting .zip, which ZipArchive
     * finds from there; any other isn't a package.
     */
    kProgram,
};

/** Where a package starts in its file, and what kind it is. */
struct ContentArchiveKind {
    ContentArchiveFormat format = ContentArchiveFormat::kOther;
    /** Past the program of a self-extracting package; else 0. */
    uint64_t offset = 0;
    bool operator==(const ContentArchiveKind &) const = default;
};

/**
 * Tells a package by its first bytes. A Windows program (a self-extracting
 * package) is looked in past the end of its sections, where such programs
 * keep what they unpack: a 7-Zip or RAR package starting in the first
 * MiB there, after whatever the program reads first (7-Zip's installer
 * settings, say), is the package. So is an NSIS installer's
 * firstheader there, which NSIS keeps at a multiple of 512 bytes from the
 * file's start. An Inno Setup installer is told first, by the offset table
 * its loader keeps among its own resources, inside its sections; then an
 * EA car installer, by the table right after its sections.
 */
ContentArchiveKind findContentArchive(const std::filesystem::path &path);

/**
 * A 7-Zip or RAR package's files, read with libarchive (P6.9e): only
 * plain files, by the sizes it declares, each read through to the end and
 * checked against its own CRC by the reader. Folders are left out, as
 * they're made for the files in them.
 */
class ContentArchive {
public:
    struct Entry {
        std::string name; ///< UTF-8, as stored
        uint64_t size = 0;
    };

    /**
     * Lists its files and reads every byte of them once, so whatever can't
     * be read (a way of compressing the reader hasn't, a password, damage)
     * fails here, before anything is unpacked. Fails too on a link, a
     * device, a name that isn't text, a file whose size isn't stored, more
     * than `maxFiles` files, or a file or all of them past their limits.
     * @param offset Where the package starts in the file (ContentArchiveKind).
     */
    Error open(const std::filesystem::path &path, size_t maxFiles, uint64_t maxFileBytes, uint64_t maxTotalBytes,
               uint64_t offset = 0);

    const std::vector<Entry> &entries() const { return _entries; }

    /**
     * Each file's bytes, in order, read again from the package: one that
     * isn't what open() read (the package changed since) fails.
     */
    Error read(const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const;

private:
    Error pass(const std::function<Error(size_t, std::vector<uint8_t> &)> *each, size_t maxFiles, uint64_t maxFileBytes,
               uint64_t maxTotalBytes, std::vector<Entry> &listed) const;

    std::filesystem::path _path;
    uint64_t _offset = 0; ///< where the package starts in the file
    std::vector<Entry> _entries;
    size_t _maxFiles = 0;
    uint64_t _maxFileBytes = 0;
    uint64_t _maxTotalBytes = 0;
};

} // namespace reluva
