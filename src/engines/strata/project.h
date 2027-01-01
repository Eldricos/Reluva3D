// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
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
/**
 * The folder of the editor's copies of a project's maps, the last saves and
 * the changes not saved (docs/engines/strata/systems/editor.md#backups),
 * left out of a packed game as its prefabs are.
 */
constexpr const char *kBackupsFolder = "backups";
/** The folder of pictures the editor draws under maps to trace over, and its settings for them; not packed. */
constexpr const char *kTracingFolder = "tracing";
/** The file in a project's folder that changes the things' numbers (docs/engines/strata/formats/things.md). */
constexpr const char *kThingsFile = "things.ini";

/** A run of maps played one after another, from its first to one whose exit has no next map. */
struct Episode {
    std::string title;
    std::string start;                    // the first map's name (its file's, without .smap)
    std::vector<std::string> floors = {}; // the maps a travel special goes between, floor 1 first; none for most

    /** Which floor `map` is, from 1, in any case; 0 if it's none of them. */
    int floorOf(std::string_view map) const;
};

/**
 * A game made with Strata: its folder, and what its strata.ini says
 * (docs/engines/strata/formats/project.md).
 */
struct Project {
    // Where its files are: its own folder, or the folder its pack was unpacked in.
    std::filesystem::path dir;
    // The pack it came from (docs/engines/strata/formats/pack.md), empty for a project in a folder of its own.
    std::filesystem::path pack;
    // A pack's maps, while it's read where it is rather than unpacked: there are no files to list then.
    std::vector<std::string> packedMaps;
    bool readFromPack = false;
    std::string title;
    std::string author;
    std::string version;
    std::string description;
    std::vector<Episode> episodes; // at least one once loaded
    /** What strata.ini holds that Strata doesn't read, by section: kept as it was by save(). */
    std::vector<std::pair<std::string, std::map<std::string, std::string>>> unknown;

    /**
     * Reads the project in `dir`: its strata.ini, or, if it has none, its
     * pack's, read where it is. A project read from a pack lists its maps,
     * but its files can't be read until it's unpacked (UnpackedPack) and
     * loaded from there.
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

/** The names in an episode's floors= list: apart by spaces, tabs or commas, as typed. */
std::vector<std::string> splitFloors(std::string_view text);
/** An episode's floors as floors= has them: apart by spaces. */
std::string joinFloors(const std::vector<std::string> &floors);

} // namespace reluva::strata
