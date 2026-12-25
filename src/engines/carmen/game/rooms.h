// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/game/agency.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/screen.h"
#include "engines/carmen/ui/windows.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::carmen {

/**
 * The rooms of Acme's building, one or two on each floor but the lobby
 * (docs/engines/carmen/systems/building.md). Each takes the whole screen,
 * and leaves it as it is.
 */
class Rooms {
public:
    Rooms(Screen &screen, Sounds &sounds, Windows &windows, Chance &chance, Agency &agency)
        : _screen(screen), _sounds(sounds), _windows(windows), _chance(chance), _agency(agency) {}

    /**
     * Goes in where one of a floor's ways out of the lift leads.
     * @param way 0 is the desk to sign in at, or the basement's records; 1 is the door.
     * @return Whether an agent has signed in.
     */
    bool enter(int floor, int way);

private:
    bool desk(int floor, bool isNew);
    /** Has the player find their name on a floor's duty roster; none if they don't. */
    std::optional<Agent> choose(int floor, const std::vector<Agent> &agents);
    std::vector<Agent> agentsOf(int floor) const;

    bool personnel();
    /** Has the player fill in the form, and gives the agent they'll be; none if they don't. */
    std::optional<Agent> apply();
    std::string askName();
    void sayOnFile(const Agent &agent);

    /** Draws Diane, or one of the desks' agents, from 1 on. */
    void showStaff(int who, int bank);

    void lab();
    void lounge();
    void fame();
    void playScene(uint16_t set, const Animation &animation, uint16_t sayings);

    /** Says something in a bubble, till the player does something. */
    void say(const std::string &words, const Rect &area);
    std::string rankName(const Agent &agent) const;
    const std::string &text(Text id) const { return _screen.data().program().text(id); }
    const std::string &text(TextGroup group, int i) const { return _screen.data().program().text(group, i); }

    Screen &_screen;
    Sounds &_sounds;
    Windows &_windows;
    Chance &_chance;
    Agency &_agency;
};

} // namespace reluva::carmen
