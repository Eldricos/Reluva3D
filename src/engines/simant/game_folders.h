// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_folders.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::simant {

/** The game's folder as its program sees it. */
constexpr const char *kGameFolder = "C:\\GAME";

/**
 * Where the program's paths are on this machine. It reads from the player's
 * copy of the game, with a mod profile's folders over it, but whatever it
 * writes goes in a folder of Reluva's, which it then sees in place of both.
 */
class GameFolders {
public:
    /**
     * @param game The player's copy. @param saves What's written; made when it's needed.
     * @param layers Read over the copy, lowest first.
     */
    GameFolders(std::filesystem::path game, std::filesystem::path saves, std::vector<ContentFolderLayer> layers = {})
        : _game(std::move(game)), _saves(std::move(saves)), _layers(std::move(layers)) {}

    /** For Win16Process::mapPath: a file or folder, from its whole path in capitals. */
    std::optional<std::filesystem::path> find(const std::string &path, bool forWriting) const;
    /** For Win16Process::listedFolders. */
    std::vector<std::filesystem::path> list(const std::string &path) const;

private:
    std::filesystem::path _game;
    std::filesystem::path _saves;
    std::vector<ContentFolderLayer> _layers;
};

} // namespace reluva::simant
