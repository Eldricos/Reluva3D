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

/**
 * Whether Inno Setup's offset table starts `head`: its ID, then a CRC-32
 * over the rest that matches. Its loader keeps the table among its
 * resources, to find the setup data put after its program.
 */
bool isInnoTable(const uint8_t *head, size_t size);

/**
 * What an Inno Setup installer (5.5.0 to 7.1, ANSI or Unicode) puts in the
 * folder it installs to, read from its entries without running it
 * (P6.9f3). The files it installs under {app}, as it starts on Windows 10,
 * are the package, named from there: those of the components its first
 * setup type chooses and the tasks checked at first, in any of its
 * languages. What it would do besides, that Reluva can't do for it,
 * refuses it with each reason: its own code ([Code]), programs run,
 * registry or INI entries, files deleted, put outside {app} or where it
 * works out as it runs, files registered, downloaded, unpacked from
 * archives or copied from outside it, a password, encryption, data kept
 * in other files, or two files in one place.
 */
class InnoInstaller {
public:
    struct File {
        std::string name; ///< under {app}, '/' separated
        uint64_t size = 0;
    };

    /**
     * Reads the installer whose offset table is at `offset`, follows its
     * entries, and unpacks every file once, checking each against its
     * SHA-1 or SHA-256, so one that can't be read fails here.
     * @param maxFileBytes Also the most a chunk of files compressed
     *        together, which is unpacked whole, may come to.
     */
    Error open(const std::filesystem::path &path, uint64_t offset, size_t maxFiles, uint64_t maxFileBytes,
               uint64_t maxTotalBytes);

    const std::vector<File> &files() const { return _files; }

    /**
     * Each file's bytes, in the order of files(), unpacked again and
     * checked against the hash open() read.
     */
    Error read(const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const;

private:
    enum class Method { kStored, kZlib, kBzip2, kLzma1, kLzma2 };

    /** Where a file's bytes are, from its file location entry. */
    struct Location {
        uint64_t start = 0;  ///< the chunk's, from where the chunks start
        uint64_t packed = 0; ///< the chunk's size, after its "zlb\x1A"
        uint64_t offset = 0; ///< the file's, in the unpacked chunk
        uint64_t size = 0;
        bool compressed = false;
        bool calls = false;        ///< x86 CALL and JMP targets were made absolute
        std::vector<uint8_t> hash; ///< SHA-1 (to 6.3) or SHA-256 (6.4 on)
    };

    /** A chunk, unpacked as far as `need` bytes at least. */
    Error chunk(std::ifstream &in, const Location &at, uint64_t need, std::vector<uint8_t> &out) const;
    /** Every file, chunk by chunk, each checked against its hash. */
    Error unpack(std::ifstream &in, const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const;

    std::filesystem::path _path;
    std::string _where;
    uint64_t _chunksAt = 0; ///< where the chunks' offsets count from
    uint64_t _fileSize = 0;
    Method _method = Method::kStored;
    uint64_t _maxFileBytes = 0;
    std::vector<File> _files;
    std::vector<Location> _locations; ///< for each file
};

} // namespace reluva
