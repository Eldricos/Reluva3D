// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::unreal {

/** Whose story of The Fallen's three is being played; the values are the `character` fact's. */
enum class Character { kNone, kSisko, kKira, kWorf };

/**
 * How far the player has come in The Fallen, for the achievements
 * (docs/engines/unreal/games/ds9fallen/systems/achievements.md).
 */
class StoryProgress {
public:
    /** How a level came to be started. */
    enum class How {
        kTravel,  ///< The game went on to it.
        kRestart, ///< The same level, from its beginning.
        kLoad,    ///< A saved game.
        kPicked,  ///< Not by the game (the data viewer, a tool).
    };

    /** What the running level says of itself. */
    struct Level {
        std::string map;
        Character character = Character::kNone;
        /** LevelInfo's Objective_State by number: -1 not yet given, 0 open, above 0 done; none if it has no such one. */
        std::vector<std::optional<int>> objectives;
        int beaconsOff = 0; ///< SR-III's distress beacons switched off.
    };

    /** Every fact's name. */
    static const std::vector<std::string> &facts();

    /**
     * A level has started.
     * @param url What the game asked to travel to ("Map/Portal").
     * @return Whether the story went on to it, so that what it changes is the player's doing.
     */
    bool begin(How how, const std::string &url, const Level &level);
    /** A fact's value now; none if it means nothing here. */
    std::optional<int64_t> fact(const Level &level, std::string_view name) const;

private:
    // The mission of the level started last, 0 for one between missions.
    int _playing = 0;
    std::string _map;
    Character _character = Character::kNone;
    std::optional<int> _finished; // the last mission finished, 0 for none
    bool _unbroken = false;
    std::optional<bool> _trained;
};

} // namespace reluva::unreal
