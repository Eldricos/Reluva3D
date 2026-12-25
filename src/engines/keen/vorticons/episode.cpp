// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/episode.h"

#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/episode1/episode.h"
#include "engines/keen/vorticons/episode2/episode.h"
#include "engines/keen/vorticons/episode3/episode.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/overworld.h"
#include "engines/keen/vorticons/saves.h"
#include "engines/keen/vorticons/title.h"

#include <string>

namespace reluva::keen::vorticons {

const Episode &episodeOf(int number) {
    return number == 3 ? episode3::episode() : number == 2 ? episode2::episode() : episode1::episode();
}

Error check(const Data &data) {
    constexpr size_t kGlyphs = 256;
    const Graphics &graphics = data.graphics;
    const Episode &episode = episodeOf(data.episode);
    if (graphics.tiles.size() <= episode.lastTile() || graphics.glyphs.size() < kGlyphs ||
        graphics.sprites.size() <= episode.lastSprite() || graphics.pictures.size() <= size_t(episode.pictures().last))
        return Error::fail("EGAHEAD.CK" + std::to_string(data.episode) + " hasn't got all of the game's pictures");
    return Error::success();
}

// (0x7913)
void play(Game &game, std::optional<char> slot) {
    loadControls(game);
    game.console.setLight(Light::kBlack);
    if (slot && loadGame(game, *slot))
        game.episode.map(game)->play();
    const std::unique_ptr<Title> title = game.episode.title(game);
    while (true) {
        title->show();
        game.episode.map(game)->play();
    }
}

} // namespace reluva::keen::vorticons
