// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/starfighter/formats/packfile.h"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::starfighter {

/** An install's files: those in its three packfiles, and the streamed sound and movies beside them. */
class GameData {
public:
    struct File {
        std::string name;             ///< without its folders, as it's spelled
        size_t packfile = 0;          ///< which of the three; kOnDisk for a file of its own
        Packfile::Entry entry;        ///< in the packfile
        std::filesystem::path onDisk; ///< a file of its own
    };
    static constexpr size_t kOnDisk = size_t(-1);

    /** Opens the game in `dir`, the folder with Game in it. */
    Error open(const std::filesystem::path &dir);

    /** Every file whose name ends in `ending` (".tga"), by name; a packfile's before the disk's. */
    std::vector<const File *> filesEnding(std::string_view ending) const;
    /**
     * The file of that name, in any case; null for none. No two of the
     * packfiles' share one in the release known; the first is taken.
     */
    const File *find(std::string_view name) const;
    Error read(const File &file, std::vector<uint8_t> &out) const;
    /** The same as text, its bytes as they are (Windows-1252). */
    Error readText(const File &file, std::string &out) const;

private:
    std::vector<Packfile> _packfiles;
    std::multimap<std::string, File> _files; // by name in lower case
};

} // namespace reluva::starfighter
