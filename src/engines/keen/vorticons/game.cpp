// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/game.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/objects.h"

#include <algorithm>
#include <string>

namespace reluva::keen::vorticons {

namespace {

constexpr int kLives = 4;
constexpr int kKeenNumber = 0xff; // in a level's objects
// Where he is in the view of the map as a game starts.
constexpr int32_t kStartX = 9 * kTile;
constexpr int32_t kStartY = 3 * kTile;

} // namespace

const Level &Game::level(int number) const {
    static const Level kNone;
    const std::string digits = std::to_string(number);
    const std::string name = "LEVEL" + std::string(digits.size() < 2 ? "0" : "") + digits;
    const auto found = std::ranges::find(data.levels, name, &Data::NamedLevel::name);
    return found == data.levels.end() ? kNone : found->level;
}

void Game::startNew() {
    progress = {};
    progress.lives = kLives;
    episode.equip(progress);
    lastExtraLife = 0;
    const Level &map = level(kMapLevel);
    const auto keen = std::ranges::find(map.objects, kKeenNumber);
    if (keen == map.objects.end())
        return;
    const int at = int(keen - map.objects.begin());
    progress.mapX = at % map.width * kTile;
    progress.mapY = at / map.width * kTile;
    progress.mapViewX = progress.mapX - kStartX;
    progress.mapViewY = progress.mapY - kStartY;
}

void Game::showScreen(const std::string &name) {
    const auto found = std::ranges::find(data.screens, name, &NamedPicture::name);
    page.setPan(0, 0);
    if (found != data.screens.end())
        page.drawAt(found->picture, Page::kFirstColumn, 0);
    console.show(page);
}

int Game::step() {
    scene.clear();
    return console.step();
}

} // namespace reluva::keen::vorticons
