// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 1's pages. See docs/engines/keen/systems/vorticons-menus.md.

#include "engines/keen/vorticons/episode1/episode_title.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/episode1/art.h"
#include "engines/keen/vorticons/episode1/words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"
#include "engines/keen/vorticons/saves.h"

#include <array>

namespace reluva::keen::vorticons::episode1 {

namespace {

constexpr int32_t kTop = 2 * kTile;

} // namespace

// (0x986c)
Title::Page EpisodeTitle::scoresPage() {
    constexpr int kColumn = 84; // of the background
    constexpr int kFirstRow = 8;
    // For each part of the ship a tile, the first of four that take turns.
    constexpr std::array<uint16_t, 4> kPartTiles = {0xdd, 0xed, 0xf1, 0xf5};
    const Scores scores = loadScores(_game);
    for (size_t i = 0; i < Scores::kCount; ++i) {
        for (size_t part = 0; part < kPartTiles.size(); ++part) {
            const size_t at = (tileOf(kTop) + (kFirstRow + i * 2) / 2) * size_t(_level.width) + kColumn + 14 + part;
            if (scores.entries[i].parts[part] && at < _level.tiles.size())
                _level.tiles[at] = uint16_t(kPartTiles[part] + i % 4);
        }
    }
    return {kColumn * kTile, kTop, [this, scores] {
                drawPicture(15, 7, picture::kHighScores);
                drawPicture(9, 44, picture::kNames);
                drawPicture(23, 44, picture::kScores);
                drawPicture(33, 44, picture::kParts);
                printScores(scores, 9, 29);
            }};
}

// (0xa497)
Title::Page EpisodeTitle::orderingPage() const {
    return {22 * kTile, kTop, [this] {
                constexpr std::array<Lines, 4> kParts = {{{7, 12}, {1, 5}, {9, 4}, {1, 0}}};
                printLines(words::kOrdering, kParts, 4);
            }};
}

void EpisodeTitle::startFigure() {
    _place = 0;
    _stepsHere = 0;
    _picture = 0;
}

// (0xa33b)
void EpisodeTitle::moveFigure(const Page &page, int step) {
    constexpr int kTurnSteps = 6; // that a picture is shown for
    constexpr int kPlaceSteps = 500;
    constexpr int kPictures = 8;
    struct Place {
        int32_t x;
        int32_t y;
        int picture;
    };
    constexpr std::array<Place, 2> kPlaces = {
        {{0x9000, 0x9700, sprite::kYorpLook}, {0x8d00, 0x8f00, sprite::kGargLook}}};
    if (step % kTurnSteps == 0) {
        _picture += _game.random.upTo(3) - 2;
        if (_picture < 0 || _picture >= kPictures)
            _picture = _game.random.upTo(49) / 7;
    }
    if (++_stepsHere > kPlaceSteps) {
        _stepsHere = 0;
        _place ^= 1;
    }
    const Place &at = kPlaces[_place];
    _game.scene.addSprite(page.x + at.x, page.y + at.y, at.picture + _picture);
}

// (0x96e2)
void EpisodeTitle::showPreviews() {
    constexpr int kFrames = 300;
    _game.showScreen("PREVIEW2");
    _console.fadeIn();
    _console.frames(kFrames);
    _console.fadeOut();
    _game.showScreen("PREVIEW3");
    _console.fadeIn();
    _console.frames(kFrames);
    readText(_game, "PREVIEWS", 0, 22);
}

} // namespace reluva::keen::vorticons::episode1
