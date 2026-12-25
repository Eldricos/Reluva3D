// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/episode3/episode_title.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/episode3/art.h"
#include "engines/keen/vorticons/episode3/words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"
#include "engines/keen/vorticons/saves.h"

#include <array>

namespace reluva::keen::vorticons::episode3 {

namespace {

constexpr int32_t kTop = 2 * kTile;

// Where Keen is on the page about ordering, and how far down the Foob.
constexpr int32_t kKeenX = kTile / 2;
constexpr int32_t kKeenY = 0xb000;
constexpr int32_t kFoobY = 0xb800;
constexpr int32_t kFoobFrom = 0x15400;
constexpr int32_t kRunning = 0x600; // a step

} // namespace

Title::Page EpisodeTitle::scoresPage() {
    const Scores scores = loadScores(_game);
    return {84 * kTile, kTop, [this, scores] {
                drawPicture(15, 7, picture::kHighScores);
                drawPicture(14, 44, picture::kNames);
                drawPicture(28, 44, picture::kScores);
                printScores(scores, 14, 34);
            }};
}

Title::Page EpisodeTitle::orderingPage() const {
    return {22 * kTile, kTop, [this] {
                constexpr std::array<Lines, 1> kParts = {{{14, 4}}};
                printLines(words::kOrdering, kParts, 4);
            }};
}

void EpisodeTitle::startFigure() {
    _speed = 0;
    _steps = 0;
    _waiting = 100;
}

// (0xab28)
void EpisodeTitle::moveFigure(const Page &page, int step) {
    constexpr int32_t kWalking = 0x100;
    constexpr int kLastSteps = 10; // for which Keen has his pistol out
    const bool aiming = _steps > 0 && _steps <= kLastSteps && _speed < 0;
    _game.scene.addSprite(page.x + kKeenX, page.y + kKeenY, aiming ? sprite::kShootRight : sprite::kWalkRight);
    if (_waiting && --_waiting == 0) {
        _foobX = kFoobFrom;
        _speed = -kWalking;
        _steps = _game.random.upTo(175) + 100;
    }
    if (!_steps)
        return;
    _foobX += _speed;
    _game.scene.addSprite(page.x + _foobX, page.y + kFoobY,
                          (_speed < 0 ? sprite::kFoobLeft : sprite::kFoobRight) + step / 2 % 2);
    if (--_steps)
        return;
    if (_speed < 0) {
        startle(page);
        _speed = kRunning;
        _steps = (kFoobFrom - _foobX) / kRunning;
    } else {
        _speed = 0;
        _waiting = _game.random.upTo(50) + 10;
    }
}

void EpisodeTitle::startle(const Page &page) {
    _console.play(sound::kFoob);
    for (int i = 0; i < 2; ++i) {
        _game.step();
        _game.scene.addSprite(page.x + kKeenX, page.y + kKeenY, sprite::kShootRight);
        _game.scene.addSprite(page.x + _foobX, page.y + kFoobY, sprite::kFoobScared + i);
        drawPage(page);
    }
}

void EpisodeTitle::showPreviews() {
    drawText(_game, "PREVIEWS", 0, 22);
    _console.fadeIn();
    readText(_game, "PREVIEWS", 0, 22);
}

} // namespace reluva::keen::vorticons::episode3
