// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/editor/project_ops.h"

#include "common/fs.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/world/level.h"

#include <system_error>

namespace reluva::strata::edit {

namespace {

// Map names are matched in any case, as their files are.
bool sameName(const std::string &a, const std::string &b) {
    return fs::toLower(a) == fs::toLower(b);
}

bool isFile(const std::filesystem::path &file) {
    std::error_code ec;
    return std::filesystem::is_regular_file(file, ec);
}

Error removeFile(const std::filesystem::path &file, const std::string &what) {
    std::error_code ec;
    if (!std::filesystem::remove(file, ec) || ec)
        return Error::fail(what + " can't be deleted" + (ec ? ": " + ec.message() : std::string()));
    return Error::success();
}

} // namespace

Error addEpisode(Project &project, const std::string &start) {
    if (!validMapName(start))
        return Error::fail("an episode starts at a map, and " + start + " can't be one's name");
    project.episodes.push_back({"Episode " + std::to_string(project.episodes.size() + 1), start});
    if (Error e = project.save()) {
        project.episodes.pop_back();
        return e;
    }
    return Error::success();
}

Error removeEpisode(Project &project, size_t index) {
    if (index >= project.episodes.size())
        return Error::fail("there's no episode " + std::to_string(index + 1));
    if (project.episodes.size() == 1)
        return Error::fail("a project needs an episode for New Game to start");
    const Episode gone = project.episodes[index];
    project.episodes.erase(project.episodes.begin() + std::ptrdiff_t(index));
    if (Error e = project.save()) {
        project.episodes.insert(project.episodes.begin() + std::ptrdiff_t(index), gone);
        return e;
    }
    return Error::success();
}

std::vector<std::string> mapsNaming(const Project &project, TextureSet &textures, const std::string &name) {
    std::vector<std::string> out;
    for (const std::string &other : project.maps()) {
        if (sameName(other, name))
            continue;
        Level level;
        if (loadMap(project.mapFile(other), textures, level) || sameName(level.info.next, name) ||
            sameName(level.info.secretNext, name))
            out.push_back(other);
    }
    return out;
}

Error renameMap(Project &project, TextureSet &textures, const std::string &from, const std::string &to,
                const std::string &skip, std::vector<std::string> *rewritten) {
    if (!validMapName(to))
        return Error::fail("a map's name is letters, digits, _ and -, 32 at most");
    const std::filesystem::path old = project.mapFile(from);
    if (!isFile(old))
        return Error::fail("there's no map " + from);
    // The same name in another case is a rename of the file only; any other name must be free.
    if (!sameName(from, to) && isFile(project.mapFile(to)))
        return Error::fail("there's a map " + to + " already");
    const std::vector<std::string> naming = mapsNaming(project, textures, from);
    std::error_code ec;
    std::filesystem::rename(old, old.parent_path() / (to + kMapExtension), ec);
    if (ec)
        return Error::fail(from + " can't be renamed: " + ec.message());
    if (isFile(scriptFile(old))) {
        std::filesystem::rename(scriptFile(old), old.parent_path() / (to + kScriptFileExtension), ec);
        if (ec)
            return Error::fail("renamed, but its script can't be: " + ec.message());
    }

    bool episodes = false;
    for (Episode &e : project.episodes)
        if (sameName(e.start, from)) {
            e.start = to;
            episodes = true;
        }
    if (episodes)
        if (Error e = project.save())
            return Error::fail("renamed, but strata.ini still starts an episode at " + from + ": " + e.message);
    for (const std::string &other : naming) {
        if (sameName(other, skip))
            continue;
        Level level;
        const std::filesystem::path file = project.mapFile(other);
        if (Error e = loadMap(file, textures, level))
            return Error::fail("renamed, but " + other + " can't be read to say so: " + e.message);
        if (sameName(level.info.next, from))
            level.info.next = to;
        if (sameName(level.info.secretNext, from))
            level.info.secretNext = to;
        if (Error e = saveMap(file, level, textures))
            return Error::fail("renamed, but " + other + " still names " + from + ": " + e.message);
        if (rewritten)
            rewritten->push_back(other);
    }
    return Error::success();
}

Error deleteMap(Project &project, const std::string &name) {
    for (size_t i = 0; i < project.episodes.size(); ++i)
        if (sameName(project.episodes[i].start, name))
            return Error::fail("episode " + std::to_string(i + 1) + " starts at " + name +
                               ": start it at another map first");
    const std::filesystem::path file = project.mapFile(name);
    if (!isFile(file))
        return Error::fail("there's no map " + name);
    if (isFile(scriptFile(file)))
        if (Error e = removeFile(scriptFile(file), name + "'s script"))
            return e;
    return removeFile(file, name);
}

Error deletePrefab(Project &project, const std::string &name) {
    const std::filesystem::path file = project.prefabFile(name);
    if (!isFile(file))
        return Error::fail("there's no prefab " + name);
    return removeFile(file, "prefab " + name);
}

} // namespace reluva::strata::edit
