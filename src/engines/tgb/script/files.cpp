// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/script/files.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <system_error>
#include <utility>

namespace reluva::tgb {

ScriptFiles::ScriptFiles(std::filesystem::path game, std::filesystem::path written)
    : _game(std::move(game)), _written(std::move(written)) {
}

std::vector<std::string> ScriptFiles::setFolders(std::string_view folders) {
    std::vector<std::string> missing;
    _folders.clear();
    for (const std::string &folder : text::split(folders, ';')) {
        if (folder.empty())
            continue;
        if (fs::pathInside(_game, folder) && fs::findDirectory(_game, folder))
            _folders.push_back(folder);
        else
            missing.push_back(folder);
    }
    return missing;
}

std::optional<std::filesystem::path> ScriptFiles::find(std::string_view name) const {
    const std::string_view folder = name.substr(0, name.find('/'));
    const bool isOpen = std::any_of(_folders.begin(), _folders.end(),
                                    [&](const std::string &open) { return text::equalsIgnoreCase(open, folder); });
    // The files beside those folders can be read too.
    if ((!isOpen && folder.size() < name.size()) || !fs::pathInside(_game, name))
        return std::nullopt;
    if (!_written.empty())
        if (auto found = fs::findFile(_written, name))
            return found;
    return fs::findFile(_game, name);
}

std::optional<std::vector<uint8_t>> ScriptFiles::read(std::string_view name) const {
    const std::optional<std::filesystem::path> path = find(name);
    std::vector<uint8_t> contents;
    if (!path || !readFile(*path, contents))
        return std::nullopt;
    return contents;
}

bool ScriptFiles::write(std::string_view name, std::string_view contents) {
    // Not beside the folders: the program refuses that.
    if (_written.empty() || name.find('/') == std::string_view::npos || name[0] == '/')
        return false;
    std::optional<std::filesystem::path> path = fs::findFile(_written, name);
    if (!path)
        path = fs::pathInside(_written, name);
    if (!path)
        return false;
    std::error_code ec;
    std::filesystem::create_directories(path->parent_path(), ec);
    std::ofstream out(*path, std::ios::binary);
    out.write(contents.data(), std::streamsize(contents.size()));
    return bool(out.flush());
}

bool ScriptFiles::remove(std::string_view name) {
    if (_written.empty() || !fs::pathInside(_written, name))
        return false;
    const std::optional<std::filesystem::path> path = fs::findFile(_written, name);
    std::error_code ec;
    return path && std::filesystem::remove(*path, ec);
}

std::vector<std::string> ScriptFiles::matching(std::string_view pattern) const {
    std::map<std::string, std::string> found; // by their lower case, so that a written one hides the game's
    for (const std::filesystem::path &root : {_game, _written}) {
        for (const std::string &folder : _folders) {
            const std::optional<std::filesystem::path> path =
                root.empty() ? std::nullopt : fs::findDirectory(root, folder);
            if (!path)
                continue;
            std::error_code ec;
            for (auto at = std::filesystem::recursive_directory_iterator(*path, ec);
                 !ec && at != std::filesystem::recursive_directory_iterator(); at.increment(ec)) {
                const std::string name = at->path().lexically_relative(root).generic_string();
                std::error_code notFile;
                if (at->is_regular_file(notFile) && text::matchGlob(name, pattern))
                    found.try_emplace(text::toLower(name), name);
            }
        }
    }
    std::vector<std::string> names;
    names.reserve(found.size());
    for (auto &[key, name] : found)
        names.push_back(std::move(name));
    return names;
}

} // namespace reluva::tgb
