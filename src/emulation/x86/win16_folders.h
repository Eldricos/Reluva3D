// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

/**
 * Where a hosted 16-bit program's paths are on this machine. It reads from
 * the player's copy of the game, but whatever it writes goes in a folder of
 * Reluva's, which it then sees in place of the original
 * (docs/common/x86/win16-host.md).
 */
class Win16Folders {
public:
    /** The game's folder as its program sees it. */
    static constexpr const char *kGame = "C:\\GAME";

    /** @param game The player's copy. @param saves What's written; made when it's needed. */
    Win16Folders(std::filesystem::path game, std::filesystem::path saves)
        : _game(std::move(game)), _saves(std::move(saves)) {}

    /** For Win16Process::mapPath: a file or folder, from its whole path in capitals. */
    std::optional<std::filesystem::path> find(const std::string &path, bool forWriting) const;
    /** For Win16Process::listedFolders. */
    std::vector<std::filesystem::path> list(const std::string &path) const;

private:
    std::filesystem::path _game;
    std::filesystem::path _saves;
};

} // namespace reluva::x86
