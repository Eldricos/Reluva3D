// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/episode2/episode_map.h"

#include "engines/keen/vorticons/episode2/art.h"
#include "engines/keen/vorticons/episode2/ending.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/world.h"

namespace reluva::keen::vorticons::episode2 {

EpisodeMap::EpisodeMap(Game &game) : Overworld(game, {tile::kDone, tile::kBigDone, sprite::kMapRight}) {
}

bool EpisodeMap::finish(LevelEnd end) {
    if (end == LevelEnd::kLitUp) {
        loseGame();
        return true;
    }
    if (_game.progress.citiesSaved() < int(_game.progress.cities.size()))
        return false;
    showEnding(_game, _level);
    return true;
}

void EpisodeMap::loseGame() {
    explodeEarth(_game, _level);
}

} // namespace reluva::keen::vorticons::episode2
