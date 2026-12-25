// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game_files.h"

#include "common/fs.h"

#include <algorithm>
#include <map>
#include <optional>
#include <string>

namespace reluva::jedi {

namespace {

constexpr const char *kGobs[] = {"DARK.GOB", "SOUNDS.GOB", "TEXTURES.GOB", "SPRITES.GOB"};

} // namespace

Error GameFiles::open(const std::filesystem::path &install, const Places &places) {
    _folders.clear();
    _loose.clear();
    _gobs.clear();
    _lfds.clear();

    std::vector<std::optional<std::filesystem::path>> folders = {install, fs::findDirectory(install, "LFD")};
    if (!places.cd.empty()) {
        folders.push_back(fs::findDirectory(places.cd, "DARK"));
        folders.push_back(fs::findDirectory(places.cd, "DARK/LFD"));
    }
    std::map<std::string, std::filesystem::path> lfds;
    for (const auto &folder : folders) {
        if (!folder)
            continue;
        auto loose = std::make_unique<DirectoryArchive>();
        if (Error err = loose->open(*folder, 0))
            return err;
        for (const std::string &name : loose->list())
            if (fs::toLower(name).ends_with(".lfd"))
                lfds.emplace(fs::toLower(name), *folder / name);
        _folders.push_back(*folder);
        _loose.push_back(std::move(loose));
    }
    for (const auto &[name, path] : lfds)
        _lfds.push_back(path);

    if (!places.playerGob.empty()) {
        _gobs.push_back(std::make_unique<GobArchive>());
        if (Error err = _gobs.back()->open(places.playerGob))
            return err;
    }
    for (const char *name : kGobs) {
        std::optional<std::filesystem::path> path;
        for (size_t i = 0; i < _folders.size() && !path; ++i)
            path = fs::findFile(_folders[i], name);
        if (!path)
            return Error::fail(std::string(name) + " isn't in " + install.string());
        _gobs.push_back(std::make_unique<GobArchive>());
        if (Error err = _gobs.back()->open(*path))
            return err;
    }
    return Error::success();
}

const std::filesystem::path *GameFiles::findLfd(std::string_view name) const {
    const std::string wanted = fs::toLower(name);
    const auto found = std::ranges::find_if(
        _lfds, [&](const std::filesystem::path &path) { return fs::toLower(path.filename().string()) == wanted; });
    return found == _lfds.end() ? nullptr : &*found;
}

const Archive *GameFiles::find(std::string_view name) const {
    for (const auto &loose : _loose)
        if (loose->has(name))
            return loose.get();
    for (const auto &gob : _gobs)
        if (gob->has(name))
            return gob.get();
    return nullptr;
}

Error GameFiles::read(std::string_view name, std::vector<uint8_t> &out) const {
    if (const Archive *archive = find(name))
        return archive->read(name, out);
    out.clear();
    return Error::fail(std::string(name) + " isn't among the game's files");
}

} // namespace reluva::jedi
