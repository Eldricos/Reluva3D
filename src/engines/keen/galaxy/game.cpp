// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/game.h"

#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/control_panel.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/session.h"
#include "engines/keen/galaxy/world.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace reluva::keen::galaxy {

uint8_t DemoPlayer::held() {
    if (over)
        return keys;
    if (steps == 0)
        steps = demo->keys[next].steps;
    keys = demo->keys[next].held;
    if (--steps == 0 && ++next == demo->keys.size())
        over = true;
    return keys;
}

Game::Game(const Data &gameData, Console &gameConsole, std::filesystem::path gameDir, std::filesystem::path gameSaves)
    : data(gameData), episode(episodeOf(gameData.episode)), dir(std::move(gameDir)), saves(std::move(gameSaves)),
      console(gameConsole), random(gameData.program.randomNumbers()),
      firstSprite(int(Graphics::kFirstPicture + gameData.graphics.pictures.size())),
      panel(std::make_unique<ControlPanel>(*this)) {
    loadSettings(*this);
}

Game::~Game() = default;

const Extra *Game::extra(size_t chunk) const {
    const auto found = std::ranges::find(data.graphics.extras, chunk, &Extra::chunk);
    return found == data.graphics.extras.end() ? nullptr : &*found;
}

void Game::startRandom() {
    random.setPlace(demo.demo ? 0 : seed.value_or(uint8_t(console.hundredths())));
}

bool Game::hasLevel(int number) const {
    return std::ranges::find(data.maps, number, &Map::number) != data.maps.end();
}

const Map &Game::map(int number) const {
    return *std::ranges::find(data.maps, number, &Map::number);
}

Leaving Game::playDemo(int number) {
    std::vector<const Extra *> demos;
    for (const Extra &extra : data.graphics.extras)
        if (extra.kind == ExtraKind::kDemo)
            demos.push_back(&extra);
    Demo keys;
    if (size_t(number) >= demos.size() || readDemo(demos[size_t(number)]->bytes, keys) || keys.keys.empty())
        return Leaving::kDone;
    progress = {};
    progress.level = keys.level;
    demo = {.demo = &keys};
    World level(*this, map(keys.level));
    enterLevel(*this);
    const Leaving how = level.play();
    world = nullptr;
    demo = {};
    return how;
}

} // namespace reluva::keen::galaxy
