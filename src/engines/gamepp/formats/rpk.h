// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::gamepp {

/**
 * One of the game's .rpk archives, as docs/engines/gamepp/formats/rpk.md
 * describes. Only the directory is kept in memory (the archives run to
 * 262 MB); each read opens the file again.
 */
class RpkArchive : public Archive {
public:
    /** One file in the archive. */
    struct Entry {
        std::string name; ///< Its folders and name, '/' between them, as stored.
        uint32_t offset = 0;
        uint32_t size = 0;
        uint32_t archive = 0; ///< 0, or which of those put over it has it.
    };

    /**
     * Reads the directory. Fails, saying what's wrong but not of which
     * file, on one cut short or that doesn't fit together.
     */
    Error open(const std::filesystem::path &path);
    /** Uses another archive's files instead of its own of the same path, and those it hasn't as well. */
    void putOver(const RpkArchive &other);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    std::string describe() const override {
        return _paths.empty() ? std::string() : _paths.front().filename().string();
    }

    /** Every file, in the directory's order. */
    const std::vector<Entry> &entries() const { return _entries; }
    /** How many folders it has, the top one not counted. */
    size_t folders() const { return _folders; }

private:
    std::vector<std::filesystem::path> _paths; // its own, and those put over it
    std::vector<Entry> _entries;
    std::unordered_map<std::string, size_t> _byName; // normalized name -> _entries index
    size_t _folders = 0;
};

/** The archive's layout, for the reader and the tests that build one. */
///@{
constexpr char kRpkMark[16] = "Ronin PakFile\r\n";
constexpr uint32_t kRpkHeaderSize = 20;  // the mark, and how far on the directory is
constexpr uint32_t kRpkTrailerSize = 24; // how far back the header's and the directory's places are, and the mark
constexpr uint32_t kRpkTopFolder = 1;    // the number of the folder the others are in
constexpr uint32_t kRpkDateSize = 8;     // a file's or folder's date and time
constexpr uint32_t kRpkFolderSize = 28;  // a folder's record
constexpr uint32_t kRpkFileSize = 32;    // a file's record
///@}

} // namespace reluva::gamepp
