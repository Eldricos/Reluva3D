// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/overworld.h"

namespace reluva::keen::vorticons::episode1 {

/** Episode 1's map. */
class EpisodeMap : public Overworld {
public:
    /** `game` has to outlive it. */
    explicit EpisodeMap(Game &game);

protected:
    bool useEntrance(const Entrance &entrance) override;
    bool finish(LevelEnd end) override;
    void loseGame() override;

private:
    /** The way from the last level's teleporter to the far side of the map. */
    void teleportFromLevel();
    /** A teleporter at a place on the map at work. */
    void flicker(int x, int y, bool light);
    void showMissingParts();
};

} // namespace reluva::keen::vorticons::episode1
