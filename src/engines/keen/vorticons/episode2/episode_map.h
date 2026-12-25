// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/overworld.h"

namespace reluva::keen::vorticons::episode2 {

/** Episode 2's map. */
class EpisodeMap : public Overworld {
public:
    /** `game` has to outlive it. */
    explicit EpisodeMap(Game &game);

protected:
    bool useEntrance(const Entrance &) override { return false; }
    bool finish(LevelEnd end) override;
    void loseGame() override;
};

} // namespace reluva::keen::vorticons::episode2
