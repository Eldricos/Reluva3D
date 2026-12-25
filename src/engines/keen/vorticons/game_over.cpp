// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/game_over.h"

#include "engines/keen/vorticons/art.h"
#include "engines/keen/vorticons/episode.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"
#include "engines/keen/vorticons/saves.h"
#include "engines/keen/vorticons/title.h"

#include <memory>
#include <string>

namespace reluva::keen::vorticons {

namespace {

// Tells the player of the place, and asks for a name (0x8bd1).
void enterScore(Game &game, Scores &scores, size_t place, int column, int row) {
    constexpr uint16_t kPlaceSize = 7;
    const Program &program = game.data.program;
    const Words &words = game.episode.words();
    const Progress &progress = game.progress;
    Windows &windows = game.windows;
    windows.setMargin(column);
    windows.setPlace(column, row + 4);
    windows.print(program.string(words.yourScore));
    windows.print(std::to_string(progress.score));
    game.episode.drawFeats(game, column, row);
    windows.setPlace(column, row + 8);
    windows.print(program.string(words.congratulations));
    windows.print(program.string(words.youGot));
    windows.print(program.string(uint16_t(words.places + place * kPlaceSize)));
    windows.print(program.string(words.enterName));
    windows.show();
    game.console.clearKeys();
    scores.insert(
        place, {progress.score, windows.type(Scores::kLongestName), progress.parts, int16_t(progress.citiesSaved())});
    saveScores(game, scores);
}

} // namespace

// (0x8adf)
void showGameOver(Game &game) {
    constexpr int kFrames = 360;
    Console &console = game.console;
    Windows &windows = game.windows;
    Scores scores = loadScores(game);
    const size_t place = scores.placeOf(game.progress.score);

    // Letters only fit whole tiles.
    game.scene.setView(game.scene.viewX() & ~(kTile - 1), game.scene.viewY() & ~(kTile - 1));
    console.step();
    game.scene.draw(game.page, console.lastStep(), Game::kTilePace);
    windows.setPlace(7, 10);
    if (place < Scores::kCount)
        windows.open(32, 13);
    const int column = windows.column();
    const int row = windows.row();
    game.page.drawAt(game.data.graphics.pictures[size_t(game.episode.pictures().gameOver)].picture, column + 9,
                     row * 8);
    windows.show();
    console.play(sound::kGameOver);
    if (place < Scores::kCount)
        enterScore(game, scores, place, column + 1, row);
    while (console.controls().button())
        console.frames(1);
    console.clearKeys();
    if (place == Scores::kCount)
        for (int i = 0; i < kFrames && !console.controls().button() && !console.keyWaiting(); ++i)
            console.frames(1);
    console.fadeOut();
    console.clearKeys();
    game.episode.title(game)->showScores();
}

} // namespace reluva::keen::vorticons
