// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A folder of the game's as a mod profile's layers show it (T47): the
// game finds each file by name from its folder or a level's, so a
// layer's file of that name is found first. See
// docs/engines/phoenixvr/games/shmummy/systems/content.md.

#include "common/content_folder_layer.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::phoenixvr {

/** The game's folder, or one in it, with the layers read over the release (lowest first). */
class Folder {
public:
    Folder() = default;
    /** The release's folder with nothing over it; not explicit, as a plain folder is one. */
    Folder(std::filesystem::path release);
    Folder(std::filesystem::path release, std::vector<ContentFolderLayer> layers);

    /** The folder `relative` ('/' between names) in this one, as the layers show it too. */
    Folder in(std::string_view relative) const;
    /**
     * The file or folder `name` in it, any case: the highest layer's
     * (findLayeredPath), then the release's; nothing if none has it.
     */
    std::optional<std::filesystem::path> find(std::string_view name) const;
    /** The release's folder of the same name, for messages. */
    std::filesystem::path releasePath() const;
    /**
     * Told each file found from now on, by this folder and every one made
     * from it (in, copies): for the tools, which check what a run reads.
     */
    void watch(std::function<void(const std::filesystem::path &)> found) const;
    /** Its name from the game's folder: empty for the game's own. */
    const std::string &relative() const { return _relative; }

private:
    struct Base {
        std::filesystem::path release;
        std::vector<ContentFolderLayer> layers;
        mutable std::function<void(const std::filesystem::path &)> found;
    };
    std::shared_ptr<const Base> _base;
    std::string _relative;
};

} // namespace reluva::phoenixvr
