// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/game_over.h"

#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/episode1_words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"
#include "engines/keen/vorticons/saves.h"
#include "engines/keen/vorticons/title.h"

#include <string>

namespace reluva::keen::vorticons {

namespace {

// Tells the player of the place, and asks for a name (0x8bd1).
void enterScore(Game &game, Scores &scores, size_t place, int column, int row) {
    constexpr int kPartsColumn = 11;
    constexpr uint16_t kPlaceSize = 7;
    const Program &program = game.data.program;
    const Progress &progress = game.progress;
    Windows &windows = game.windows;
    windows.setMargin(column);
    windows.setPlace(column, row + 4);
    windows.print(program.string(words::kYourScore));
    windows.print(std::to_string(progress.score));
    for (int i = 0; i < int(progress.parts.size()); ++i)
        if (progress.parts[size_t(i)])
            game.page.drawAt(game.data.graphics.tiles[size_t(tile::kPart + i)], column + kPartsColumn + i * 2,
                             (row + 6) * 8 - 4);
    windows.setPlace(column, row + 8);
    windows.print(program.string(words::kCongratulations));
    windows.print(program.string(words::kYouGot));
    windows.print(program.string(uint16_t(words::kPlaces + place * kPlaceSize)));
    windows.print(program.string(words::kEnterName));
    windows.show();
    game.console.clearKeys();
    scores.insert(place, {progress.score, windows.type(Scores::kLongestName), progress.parts});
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
    game.page.drawAt(game.data.graphics.pictures[picture::kGameOver].picture, column + 9, row * 8);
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
    Title(game).showScores();
}

} // namespace reluva::keen::vorticons
