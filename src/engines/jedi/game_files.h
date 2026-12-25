// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "engines/jedi/formats/archives.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

namespace reluva::jedi {

/**
 * Every file the game can open, found in its own order (0x1f60d): loose
 * files beside the program, in its LFD folder, and in the CD's DARK and
 * DARK/LFD; then those in the .gob archives, the player's own first. See
 * docs/engines/jedi/games/darkforces/systems/game-files.md.
 */
class GameFiles {
public:
    /** Where to look, but for the install. */
    struct Places {
        std::filesystem::path cd;        // its root; empty without one
        std::filesystem::path playerGob; // empty without one
    };

    /**
     * Lists the folders and opens the archives, which may be on the CD, as
     * a small install leaves them; fails if one isn't there or can't be read.
     */
    Error open(const std::filesystem::path &install, const Places &places);
    Error open(const std::filesystem::path &install) { return open(install, Places()); }

    /** The .gob archives, in the order they are searched. */
    const std::vector<std::unique_ptr<GobArchive>> &gobs() const { return _gobs; }
    /** The .lfd archives there are, by name, each where it would be opened from. */
    const std::vector<std::filesystem::path> &lfds() const { return _lfds; }
    /** One of them, by its name with ".lfd", or nullptr. */
    const std::filesystem::path *findLfd(std::string_view name) const;

    /** Where a file would be read from, or nullptr. */
    const Archive *find(std::string_view name) const;
    /** A file, from where it's found first. */
    Error read(std::string_view name, std::vector<uint8_t> &out) const;

private:
    std::vector<std::filesystem::path> _folders;
    std::vector<std::unique_ptr<DirectoryArchive>> _loose; // for each of _folders
    std::vector<std::unique_ptr<GobArchive>> _gobs;
    std::vector<std::filesystem::path> _lfds;
};

} // namespace reluva::jedi
