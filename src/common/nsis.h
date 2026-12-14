// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace reluva {

/** Whether a firstheader (NSIS's mark: flags, 0xDEADBEEF, "NullsoftInst") starts `head`. */
bool isNsisHeader(const uint8_t *head, size_t size);

/**
 * What an NSIS installer (NSIS 2 and 3, ANSI or Unicode; zlib, bzip2 or
 * LZMA, solid or not) puts in the folder it installs to, read from its
 * script without running it (P6.9f2). The sections chosen when it starts
 * are followed through, with the functions they call, as straight lines:
 * every file they unpack under $INSTDIR is one of the package's, named
 * from there, whichever way the script's tests would go. What the
 * script would do besides, that Reluva can't do for it, refuses it with
 * each reason: running a program, a plugin that isn't only for its
 * pages, deleting, moving or writing to files in $INSTDIR, files put
 * outside it, a place it works out as it runs, or two files in one place.
 */
class NsisInstaller {
public:
    struct File {
        std::string name; ///< under $INSTDIR, '/' separated
        uint64_t size = 0;
    };

    /**
     * Reads the installer whose firstheader is at `offset`, checks its
     * CRC-32 (over the file from its 513th byte, as NSIS does), follows its
     * script, and unpacks every file once, so one that can't be read fails
     * here.
     * @param maxFileBytes Also the most a solid installer's stream, which
     *        is unpacked whole, may come to.
     */
    Error open(const std::filesystem::path &path, uint64_t offset, size_t maxFiles, uint64_t maxFileBytes,
               uint64_t maxTotalBytes);

    const std::vector<File> &files() const { return _files; }

    /**
     * Each file's bytes, in the order of files(), unpacked again from the
     * installer once its size and CRC show it's the one open() read.
     */
    Error read(const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const;

private:
    enum class Method { kDeflate, kBzip2, kLzma };

    Error unpack(const uint8_t *data, size_t size, size_t maxSize, std::vector<uint8_t> &out) const;
    /** The data block's item at `at`, unpacked. */
    Error item(const std::vector<uint8_t> &solid, std::ifstream &in, uint32_t at, uint64_t maxSize,
               const std::string &name, std::vector<uint8_t> &out) const;
    Error stream(std::ifstream &in, std::vector<uint8_t> &out) const;
    /** Fails with no message when the CRC doesn't match. */
    Error checkCrc(std::ifstream &in) const;

    std::filesystem::path _path;
    std::string _where;
    uint64_t _dataStart = 0; ///< in the file, for an installer that isn't solid
    uint64_t _end = 0;       ///< where its data ends in the file, before its CRC
    uint64_t _fileSize = 0;
    bool _crc = false;
    uint64_t _headerAt = 0; ///< in the file, after the firstheader
    Method _method = Method::kDeflate;
    bool _solid = false;
    uint64_t _maxFileBytes = 0;
    std::vector<File> _files;
    std::vector<uint32_t> _items; ///< each file's offset in the data block
};

} // namespace reluva
