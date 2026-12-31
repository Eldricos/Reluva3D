// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tgb {

/**
 * The files that the scripts see: the game's, and over them those they've
 * written, which go to a folder of our own and never to the game's. Their
 * names have '/' between folders, and no case.
 */
class ScriptFiles {
public:
    /** An empty `written` lets the scripts write nothing. */
    ScriptFiles(std::filesystem::path game, std::filesystem::path written);

    /** The game's folders that the scripts may read from: `;` between them. Gives those that aren't there. */
    std::vector<std::string> setFolders(std::string_view folders);
    const std::vector<std::string> &folders() const { return _folders; }

    bool exists(std::string_view name) const { return find(name).has_value(); }
    std::optional<std::vector<uint8_t>> read(std::string_view name) const;
    bool write(std::string_view name, std::string_view contents);
    /** Only a file that the scripts have written can go. */
    bool remove(std::string_view name);
    /** Those that match a pattern with `*` and `?`, in order of name. */
    std::vector<std::string> matching(std::string_view pattern) const;

private:
    std::optional<std::filesystem::path> find(std::string_view name) const;

    std::filesystem::path _game;
    std::filesystem::path _written;
    std::vector<std::string> _folders;
};

} // namespace reluva::tgb
