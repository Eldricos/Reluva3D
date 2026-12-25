// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::strata {

/** The project file at the top of every Strata game's folder. */
constexpr const char *kProjectFile = "strata.ini";
/** The folder of a project's maps, and of the pictures, sounds and music that replace or add to Strata's own. */
///@{
constexpr const char *kMapsFolder = "maps";
constexpr const char *kTexturesFolder = "textures";
constexpr const char *kSpritesFolder = "sprites";
constexpr const char *kSoundsFolder = "sounds";
constexpr const char *kMusicFolder = "music";
///@}
/** The folder of a project's prefabs, sectors to insert in maps (docs/engines/strata/formats/smap.md#prefabs). */
constexpr const char *kPrefabsFolder = "prefabs";
/** The file in a project's folder that changes the things' numbers (docs/engines/strata/formats/things.md). */
constexpr const char *kThingsFile = "things.ini";

/** A run of maps played one after another, from its first to one whose exit has no next map. */
struct Episode {
    std::string title;
    std::string start; // the first map's name (its file's, without .smap)
};

/**
 * A game made with Strata: its folder, and what its strata.ini says
 * (docs/engines/strata/formats/project.md).
 */
struct Project {
    std::filesystem::path dir;
    std::string title;
    std::string author;
    std::string version;
    std::string description;
    std::vector<Episode> episodes; // at least one once loaded
    /** What strata.ini holds that Strata doesn't read, by section: kept as it was by save(). */
    std::vector<std::pair<std::string, std::map<std::string, std::string>>> unknown;

    /**
     * Reads the project in `dir`.
     * @return An error saying what's missing or wrong with its strata.ini.
     */
    static Error load(const std::filesystem::path &dir, Project &out);
    /**
     * Writes the project's strata.ini back, as load() reads it.
     * @return An error, writing nothing, if an episode starts at a name no map can have.
     */
    Error save() const;

    /** The names of the maps in its maps/ folder, sorted. */
    std::vector<std::string> maps() const;
    /** The file of the map named `name`. */
    std::filesystem::path mapFile(const std::string &name) const;
    /** The names of the prefabs in its prefabs/ folder, sorted. */
    std::vector<std::string> prefabs() const;
    /** The file of the prefab named `name`, matched in any case as maps are. */
    std::filesystem::path prefabFile(const std::string &name) const;
    /** One of its folders. */
    std::filesystem::path folder(const char *name) const { return dir / name; }
};

/** Whether `name` can name a map: letters, digits, '_' and '-', 1 to 32 of them. */
bool validMapName(const std::string &name);

} // namespace reluva::strata
