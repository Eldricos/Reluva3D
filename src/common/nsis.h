// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva {

struct IsoFile;
struct IsoTrack;

/** A file an NSIS installer puts in its program's folder. */
struct NSISFile {
    std::string path;        ///< Where it's installed, from the program's folder, '/' between folders, in UTF-8.
    uint64_t offset = 0;     ///< Where its bytes are in the installer.
    uint32_t packedSize = 0; ///< How many they are.
    bool packed = false;     ///< With LZMA; or else they're the file's own.
};

/**
 * An installer made with NSIS 2 (docs/common/nsis.md), for taking the
 * program's files out of it without running it. One thread at a time.
 */
class NSISInstaller {
public:
    /**
     * Reads what `file` holds. It fails if it isn't an NSIS installer, is
     * cut short, or is of a kind that isn't read.
     */
    Error open(const std::filesystem::path &file);
    /** The same, of one on a disc's image. */
    Error open(const IsoTrack &disc, const IsoFile &file);

    /** The files for the program's folder, in the installer's order; those for elsewhere are left out. */
    const std::vector<NSISFile> &files() const { return _files; }
    /** One of them, unpacked. NSIS keeps no checksum of each: see verify(). */
    Error extract(const NSISFile &file, std::vector<uint8_t> &out) const;
    /** Checks the whole installer against its checksum, if it has one: this reads all of it. */
    Error verify() const;

private:
    Error load(const std::string &name);
    Error findData(uint64_t &start) const;
    Error readHeader(const std::vector<uint8_t> &header, uint64_t dataStart);
    Error unreadable() const;

    std::string _name; // for messages
    std::function<Error(uint64_t at, void *out, size_t n)> _read;
    uint64_t _size = 0;
    uint64_t _end = 0;         // where the files' bytes end
    bool _hasChecksum = false; // which is at _end
    std::vector<NSISFile> _files;
};

} // namespace reluva
