// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/overworld.h"

#include <array>

namespace reluva::keen::vorticons::episode3 {

/** Episode 3's map. */
class EpisodeMap : public Overworld {
public:
    /** `game` has to outlive it. */
    explicit EpisodeMap(Game &game);

protected:
    bool moveOthers() override;
    void meetOthers() override;
    void drawOthers() override;
    bool useEntrance(const Entrance &entrance) override;
    bool finish(LevelEnd end) override;
    void loseGame() override;

private:
    struct Place {
        int x = 0;
        int y = 0;
    };

    /** Finds which way the sea monster goes on. */
    void turnMonster();
    /** Has it set Keen down, if the player wants it to and there's land. */
    void landKeen();
    void teleport(int from, int to);
    void flicker(const Place &at);
    void showThought();

    std::array<Place, 16> _teleporters;

    // The sea monster: its move is what it goes at each step, its time how
    // many steps until it looks where to go on.
    Object _monster;
    Place _monsterBefore; // where it came from
    int _monsterSteps = 0;
    bool _carried = false; // Keen, by it
    int _rest = 0;         // the steps until it takes him again
};

} // namespace reluva::keen::vorticons::episode3
