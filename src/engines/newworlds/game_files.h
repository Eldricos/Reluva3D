// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_folder_layer.h"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Where New Worlds' files are found with a mod profile's folders over the
// game's (T57): Reluva is its program, finding each file by name in the
// game's folder and each archive member by name or number, so a mod's
// folders are searched first, and an archive member's file, by its name in
// the archive (str/eng/miss/rom01.stb), is read in place of the member,
// keeping its number. See docs/engines/newworlds/systems/content.md.

namespace reluva::newworlds {

/** The game's folder with the layers read over it, as contentFolderLayers gives them. */
class GameFiles {
public:
    // A path alone is the game's folder with nothing over it, as the
    // viewer and the tools read it.
    GameFiles(
        std::filesystem::path dir,
        std::vector<ContentFolderLayer> layers = {}); // NOLINT(google-explicit-constructor): a folder is a GameFiles

    /** `name` ('/' or '\\' between names, any case): the highest layer's, else the game's; nothing if none has it. */
    std::optional<std::filesystem::path> find(std::string_view name) const;
    /**
     * An archive member's file, `name` as the archive names it: a layer's
     * only, as the game's folder never holds one loose.
     */
    std::optional<std::filesystem::path> findMember(std::string_view name) const;
    /** The .cat archives the game opens, by their names at the top: the game's and the layers', each found as find() does, by name. */
    std::vector<std::filesystem::path> archives() const;
    /**
     * The sounds and music by their names in upper case without the
     * extension (.wav and .mp3, in any folder, as the missions ask for
     * them): a layer's before the game's.
     */
    std::map<std::string, std::filesystem::path> mediaFiles() const;

    const std::filesystem::path &dir() const { return _dir; }
    const std::vector<ContentFolderLayer> &layers() const { return _layers; }

    /** Told each file found in a layer or the game's folder as it is opened (find, findMember), for the content check. */
    void watch(std::function<void(const std::filesystem::path &)> told) { _told = std::move(told); }
    void tell(const std::filesystem::path &file) const;

private:
    std::filesystem::path _dir;
    std::vector<ContentFolderLayer> _layers;
    std::function<void(const std::filesystem::path &)> _told;
};

} // namespace reluva::newworlds
