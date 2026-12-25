// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Episode 2's pages. See docs/engines/keen/systems/vorticons-menus.md.

#include "engines/keen/vorticons/episode2/episode_title.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/episode2/art.h"
#include "engines/keen/vorticons/episode2/words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"
#include "engines/keen/vorticons/saves.h"

#include <array>
#include <string>

namespace reluva::keen::vorticons::episode2 {

namespace {

constexpr int32_t kTop = 2 * kTile;

} // namespace

// (0x92ed)
Title::Page EpisodeTitle::scoresPage() {
    const Scores scores = loadScores(_game);
    return {84 * kTile, kTop, [this, scores] {
                drawPicture(15, 7, picture::kHighScores);
                drawPicture(9, 44, picture::kNames);
                drawPicture(23, 44, picture::kScores);
                drawPicture(33, 40, picture::kCities);
                printScores(scores, 9, 29);
                for (int i = 0; i < int(Scores::kCount); ++i) {
                    _game.windows.setPlace(36, 8 + i * 2);
                    _game.windows.print(std::to_string(scores.entries[size_t(i)].cities), Windows::Letters::kHighlit);
                }
            }};
}

// (0x9f32)
Title::Page EpisodeTitle::orderingPage() const {
    return {22 * kTile, kTop - kTile / 4, [this] {
                constexpr std::array<Lines, 1> kParts = {{{16, 6}}};
                printLines(words::kOrdering, kParts, 3);
            }};
}

void EpisodeTitle::startFigure() {
    _x = 0;
    _y = 4;
    _way = 0;
}

// (0x9d18)
void EpisodeTitle::moveFigure(const Page &page, int step) {
    constexpr int32_t kStep = 2 * kPixel;
    // Two pixels a step. It turns as soon as it's past a side.
    enum { kRight, kDown, kLeft, kUp };
    int picture = 0;
    if (_way == kRight) {
        picture = sprite::kScrubRight;
        _x += kStep;
        if (_x > 0x12e00)
            _way = kDown;
    }
    if (_way == kLeft) {
        picture = sprite::kScrubLeft;
        _x -= kStep;
        if (_x < 2)
            _way = kUp;
    }
    if (_way == kDown) {
        picture = sprite::kScrubDown;
        _y += kStep;
        if (_y > 0xb800)
            _way = kLeft;
    } else if (_way == kUp) {
        picture = sprite::kScrubUp;
        _y -= kStep;
        if (_y < 6)
            _way = kRight;
    }
    _game.scene.addSprite(page.x + _x, page.y + _y, picture + (step / 4 % 2 == 0));
}

// (0x9175)
void EpisodeTitle::showPreviews() {
    drawText(_game, "PREVIEWS", 0, 22);
    _console.fadeIn();
    readText(_game, "PREVIEWS", 0, 22);
}

} // namespace reluva::keen::vorticons::episode2
