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

/** Where an EA car installer's table is: the offset its program reads it from (0x401305). */
inline constexpr uint64_t kEaCarTable = 0xf600;

/**
 * Whether `table` (the bytes from kEaCarTable on, as many as there are)
 * is an EA car installer's table (docs/common/ea-car-installer.md): a
 * file count and each file's size and name, the sizes coming to the
 * `fileSize` the installer has, exactly, past the table.
 */
bool isEaCarTable(const uint8_t *table, size_t size, uint64_t fileSize);

/**
 * The files of an EA car installer, which its program copies as they are
 * into a car's folder of the game's GameData/CarModel. A showcase's
 * installer, which adds to a car already installed, is refused: which
 * car's folder it goes in is the game's to tell, from the car's serial
 * number.
 */
class EaCarInstaller {
public:
    struct File {
        std::string name; ///< in the car's folder
        uint64_t size = 0;
    };

    /** Reads the table and every file's bytes once. */
    Error open(const std::filesystem::path &path, size_t maxFiles, uint64_t maxFileBytes, uint64_t maxTotalBytes);

    const std::vector<File> &files() const { return _files; }
    /** The serial number of the car it installs, as its fedata files have it at 0x18. */
    uint32_t serial() const { return _serial; }

    /** Each file's bytes, in the order of files(); one that isn't what open() read fails. */
    Error read(const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const;

private:
    Error pass(const std::function<Error(size_t, std::vector<uint8_t> &)> *each,
               std::vector<std::string> &digests) const;

    std::filesystem::path _path;
    std::string _where;
    uint64_t _fileSize = 0;
    uint32_t _serial = 0;
    std::vector<File> _files;
    std::vector<std::string> _digests; ///< each file's SHA-256, as open() read it
};

} // namespace reluva
