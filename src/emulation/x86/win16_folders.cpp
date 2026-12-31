// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/win16_folders.h"

#include "common/fs.h"

#include <algorithm>
#include <string_view>
#include <system_error>

namespace reluva::x86 {

namespace {

namespace stdfs = std::filesystem;

constexpr std::string_view kWindowsFolder = "C:\\WINDOWS";

// A file or folder, in any case; the folder itself for no name.
std::optional<stdfs::path> findIn(const stdfs::path &folder, const std::string &name) {
    std::error_code ec;
    if (folder.empty() || !stdfs::is_directory(folder, ec))
        return std::nullopt;
    if (name.empty())
        return folder;
    if (auto file = fs::findFile(folder, name))
        return file;
    return fs::findDirectory(folder, name);
}

} // namespace

std::optional<stdfs::path> Win16Folders::find(const std::string &path, bool forWriting) const {
    const std::string_view game = kGame;
    const auto isIn = [&path](std::string_view folder) {
        return path.starts_with(folder) && (path.size() == folder.size() || path[folder.size()] == '\\');
    };
    const bool isWindows = isIn(kWindowsFolder);
    const bool isGame = isIn(game);
    if (!isGame && !isWindows)
        return std::nullopt;
    std::string name = path.substr(isWindows ? 3 : std::min(path.size(), game.size() + 1));
    std::ranges::replace(name, '\\', '/');

    if (auto saved = findIn(_saves, name); saved && !name.empty())
        return saved;
    const auto original = isGame ? findIn(_game, name) : std::nullopt;
    if (!forWriting)
        return original;
    if (_saves.empty() || name.empty())
        return std::nullopt;
    const auto target = fs::pathInside(_saves, name);
    if (!target)
        return std::nullopt;
    std::error_code ec;
    stdfs::create_directories(target->parent_path(), ec);
    // It may change only part of it.
    if (original && stdfs::is_regular_file(*original, ec))
        stdfs::copy_file(*original, *target, ec);
    return ec ? std::nullopt : target;
}

std::vector<stdfs::path> Win16Folders::list(const std::string &path) const {
    std::vector<stdfs::path> folders;
    std::string name = path.starts_with(kGame) ? path.substr(std::string_view(kGame).size()) : "";
    if (path.starts_with(kGame) && (name.empty() || name[0] == '\\')) {
        std::ranges::replace(name, '\\', '/');
        while (name.starts_with('/'))
            name.erase(0, 1);
        while (name.ends_with('/'))
            name.pop_back();
        std::error_code ec;
        for (const stdfs::path &folder : {_game, _saves})
            if (const auto found = findIn(folder, name); found && stdfs::is_directory(*found, ec))
                folders.push_back(*found);
    }
    return folders;
}

} // namespace reluva::x86
