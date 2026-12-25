// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/episode1_game.h"

#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/overworld.h"
#include "engines/keen/vorticons/saves.h"
#include "engines/keen/vorticons/title.h"

#include <cstddef>

namespace reluva::keen::vorticons {

namespace {

constexpr size_t kGlyphs = 256;

} // namespace

Error checkEpisode1(const Data &data) {
    const Graphics &graphics = data.graphics;
    if (graphics.tiles.size() < data.program.tiles().size() || graphics.glyphs.size() < kGlyphs ||
        graphics.sprites.size() <= size_t(sprite::kQuestion) ||
        graphics.pictures.size() <= size_t(picture::kMakersOnTitle))
        return Error::fail("EGAHEAD.CK1 hasn't got all of the game's pictures");
    return Error::success();
}

// (0x7913)
void playEpisode1(Game &game, std::optional<char> slot) {
    loadControls(game);
    game.console.setLight(Light::kBlack);
    if (slot && loadGame(game, *slot))
        Overworld(game).play();
    Title title(game);
    while (true) {
        title.show();
        Overworld(game).play();
    }
}

} // namespace reluva::keen::vorticons
