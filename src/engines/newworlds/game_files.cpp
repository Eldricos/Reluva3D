// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/game_files.h"

#include "common/content_folders.h"
#include "engines/newworlds/formats/paths.h"

#include <algorithm>
#include <set>
#include <system_error>

namespace reluva::newworlds {

namespace stdfs = std::filesystem;

namespace {

std::string upperCase(std::string s) {
    for (char &c : s)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return s;
}

bool inFolder(const stdfs::path &file, const stdfs::path &folder) {
    const stdfs::path rel = file.lexically_normal().lexically_relative(folder.lexically_normal());
    return !rel.empty() && *rel.begin() != "..";
}

} // namespace

GameFiles::GameFiles(stdfs::path dir, std::vector<ContentFolderLayer> layers)
    : _dir(std::move(dir)), _layers(std::move(layers)) {
}

std::optional<stdfs::path> GameFiles::find(std::string_view name) const {
    std::error_code ec;
    auto found = _layers.empty() ? fs::findFile(_dir, name) : findLayeredPath(_dir, _layers, name);
    if (!found || stdfs::is_directory(*found, ec))
        return std::nullopt;
    return found;
}

std::optional<stdfs::path> GameFiles::findMember(std::string_view name) const {
    if (_layers.empty() || name.empty())
        return std::nullopt;
    const auto found = find(name);
    if (!found || inFolder(*found, _dir))
        return std::nullopt;
    return found;
}

std::vector<stdfs::path> GameFiles::archives() const {
    std::vector<std::string> names;
    std::set<std::string> known;
    std::error_code ec;
    const auto look = [&](const stdfs::path &folder) {
        for (stdfs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string leaf = fs::toUtf8(it->path().filename());
            if (fs::toLower(fs::toUtf8(it->path().extension())) == ".cat" && known.insert(fs::toLower(leaf)).second)
                names.push_back(leaf);
        }
        ec.clear();
    };
    look(_dir);
    for (const ContentFolderLayer &layer : _layers)
        look(layer.folder);
    // In the order the game's folder lists them by name, as the archives'
    // numbers don't decide which is searched first.
    std::stable_sort(names.begin(), names.end());
    std::vector<stdfs::path> out;
    for (const std::string &name : names)
        if (auto found = find(name))
            out.push_back(std::move(*found));
    return out;
}

std::map<std::string, stdfs::path> GameFiles::mediaFiles() const {
    std::map<std::string, stdfs::path> out;
    std::error_code ec;
    const auto look = [&](const stdfs::path &folder, bool layer) {
        for (stdfs::recursive_directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string ext = fs::toLower(fs::toUtf8(it->path().extension()));
            if (!it->is_regular_file(ec) || (ext != ".mp3" && ext != ".wav"))
                continue;
            // A layer's file the profile hides, or its manifest, isn't one.
            if (layer) {
                const auto found = find(fs::toUtf8(it->path().lexically_relative(folder)));
                if (!found || found->lexically_normal() != it->path().lexically_normal())
                    continue;
            }
            out.emplace(upperCase(fs::toUtf8(it->path().stem())), it->path());
        }
        ec.clear();
    };
    for (auto it = _layers.rbegin(); it != _layers.rend(); ++it)
        look(it->folder, true);
    look(_dir, false);
    return out;
}

void GameFiles::tell(const stdfs::path &file) const {
    if (_told)
        _told(file);
}

} // namespace reluva::newworlds
