// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/game.h"

#include "common/random.h"

#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr size_t kMapName = 4; // "nab1c" is a mission on "nab1"

} // namespace

Game::Game(gfx::Renderer3D &renderer, audio::Mixer &mixer, const Catalog &catalog, uint32_t seed)
    : _renderer(renderer), _mixer(mixer), _catalog(catalog), _random(seed) {
}

Game::~Game() {
    // Each uses the one before it.
    _battle.reset();
    _loading.reset();
}

Error Game::start(ShellState state) {
    return openMenus(std::move(state));
}

void Game::handle(const Event &event) {
    if (_battle)
        _battle->handle(event);
    else if (!_loading)
        _shell->handle(event);
}

void Game::update(float seconds) {
    if (_battle) {
        _battle->update(seconds);
    } else if (_loading) {
        _loading->update(seconds);
        _shell->sounds().update(seconds);
    } else {
        _shell->update(seconds);
    }
}

Error Game::draw() {
    if (_battle)
        return _battle->draw();
    return _loading ? _loading->draw() : _shell->draw();
}

Error Game::goOn() {
    if (_battle)
        return _battle->isLeaving() && !_shell->isLeaving() ? leaveBattle() : Error::success();
    if (_loading) {
        if (!_loading->isOver())
            return Error::success();
        _loading.reset();
        return startBattle();
    }
    if (_shell->isEntering()) {
        const ShellState &state = _shell->state();
        _missions.assign(state.missions.begin(), state.missions.end());
        // The scripts say whose side it is after they say what's played.
        _missions.front().side = state.side;
        for (size_t left = state.randomOrder ? _missions.size() : 1; left > 1; --left)
            std::swap(_missions[left - 1], _missions[random::below(_random, left)]);
        startLoading();
    }
    return Error::success();
}

Error Game::leaveBattle() {
    int winner = _battle->winner();
    const int team = _battle->team();
    _battle.reset();
    _missions.pop_front();
    if (winner != 0 && !_missions.empty()) {
        startLoading();
        return Error::success();
    }
    ShellState state = _shell->leave();
    // Who leaves a battle for the galaxy loses it; one of a campaign can be fought again (0x55c2d9).
    if (winner == 0)
        winner = state.conquestRules ? 3 - team : -1;
    state.lastWinner = winner;
    return openMenus(std::move(state));
}

Error Game::openMenus(ShellState state) {
    _shell.reset();
    _shell = std::make_unique<Shell>(_renderer, _mixer, _catalog, std::move(state));
    return _shell->start();
}

void Game::startLoading() {
    _loading = std::make_unique<LoadingScreen>(_renderer, _shell->sounds(), _catalog,
                                               _missions.front().map.substr(0, kMapName),
                                               [this](const std::string &key) { return _shell->localize(key); });
}

Error Game::startBattle() {
    ShellState state = _shell->leave();
    _shell.reset();
    _shell = std::make_unique<Shell>(_renderer, _mixer, _catalog, std::move(state), Shell::Place::kBattle);
    if (Error err = _shell->start())
        return err;
    _battle = std::make_unique<BattleGame>(_renderer, _catalog, *_shell, _missions.front(), uint32_t(_random()));
    if (_prepare)
        _prepare(*_battle, _missions.front());
    const Error err = _battle->start();
    if (!err)
        return err;
    // The menus say why.
    _battle.reset();
    state = _shell->leave();
    state.error = kNoticeError;
    state.errorText = toUtf16(err.message);
    return openMenus(std::move(state));
}

} // namespace reluva::zero::swbf
