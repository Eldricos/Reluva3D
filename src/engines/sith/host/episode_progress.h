// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::sith {

/**
 * What achievements are judged by: how the player is getting on in the
 * single player episode, read from the memory of the game's program
 * (docs/engines/sith/games/jk/systems/achievements.md, and Mysteries of the
 * Sith's own page). For use on the game's thread, between its frames.
 */
class EpisodeProgress {
public:
    /**
     * @param cpu Must outlive this.
     * @param program The program loaded: GameInfo::program.
     */
    EpisodeProgress(const x86::Cpu &cpu, const std::string &program);

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    /**
     * A fact's value; nothing outside the single player episode (the main
     * menu, multiplayer, a level or a saved game loading), nor for a program
     * that isn't known.
     */
    std::optional<int64_t> fact(const std::string &name) const;

    /** Whether a saved game is being loaded, when nothing in memory can be relied on. */
    void setLoading(bool loading) { _loading = loading; }

private:
    struct Code;

    bool playing() const;
    bool ownEpisode() const; // not one a player has added
    float inventory(uint32_t bin) const;
    /** How far along the episode is. */
    struct Place {
        int64_t levelsDone = 0;
        int64_t side = 0; ///< 1 the light side, 2 the dark one, 0 before the choice or without one.
        bool inLevel = false;
    };
    /** Nothing where only losing a level leads: the cut scene of a defeat. */
    std::optional<Place> place() const;
    bool inLevel() const;

    const x86::Cpu &_cpu;
    const Code *_code = nullptr;
    bool _loading = false;
};

} // namespace reluva::sith
