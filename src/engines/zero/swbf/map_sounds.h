// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/foley.h"
#include "engines/zero/formats/worlds.h"
#include "engines/zero/media/sound_player.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::zero::swbf {

/** The two wars a map's battles are in; each has sounds of its own. */
enum class Era : uint8_t { kCloneWars, kCivilWar };

/**
 * Has a player learn the sounds of a map ("nab1"), as its missions do.
 * @param data The game's _LVL_PC folder, which the catalog lists.
 * @return Whether the map has battles in that era.
 */
bool learnMapSounds(SoundPlayer &sounds, const Catalog &catalog, const std::filesystem::path &data,
                    const std::string &map, Era era);

/** The sounds of bodies on the ground of a map, in an era. */
Foley foleyOf(const Catalog &catalog, const std::string &map, Era era);

/** Something in a map that sounds by itself: a waterfall, the wind over a plain. */
struct MapSound {
    uint32_t sound = 0;
    bool stream = false;
    SoundPlace place;
};

/** What a map has of them: its regions named "soundstream" and its things of the SoundAmbience classes. */
std::vector<MapSound> mapSoundsOf(const World &world, const Catalog &catalog, size_t file);

/** Plays what a map has to sound by itself, as it's heard from where the listener is. */
class MapSounds {
public:
    /** The player must outlive it, and know the map's sounds. */
    MapSounds(SoundPlayer &player, const std::vector<MapSound> &sounds);
    ~MapSounds();
    MapSounds(const MapSounds &) = delete;
    MapSounds &operator=(const MapSounds &) = delete;

    /** A frame; before the player's own. */
    void update(const SoundListener &listener);
    /** How many can be heard now. */
    size_t heard() const;

private:
    struct Source {
        MapSound sound;
        PlayId playing = kNotPlayed;
        float gain = 0;
    };
    void playStreams();

    SoundPlayer &_player;
    std::vector<Source> _sources;
};

} // namespace reluva::zero::swbf
