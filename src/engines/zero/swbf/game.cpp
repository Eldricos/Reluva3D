// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/game.h"

#include "common/random.h"

#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr size_t kMapName = 4; // "nab1c" is a mission on "nab1"

} // namespace

Game::Game(gfx::Renderer3D &renderer, audio::Mixer &mixer, const Catalog &catalog, uint32_t seed, Network *network)
    : _renderer(renderer), _mixer(mixer), _catalog(catalog), _random(seed), _network(network) {
}

Game::~Game() {
    // Each uses the one before it.
    _battle.reset();
    _loading.reset();
}

Error Game::start(ShellState state) {
    state.net.network = _network;
    return openMenus(std::move(state));
}

void Game::setBindings(const BindingSettings &bindings) {
    _bindings = bindings;
    _menuControls = MenuControls(bindings);
}

void Game::handle(const Event &event) {
    for (const Event &each : _menuControls.take(event, !turnsByMouse(), _battle && _battle->isTyping()))
        pass(each);
}

void Game::take(const GamepadState *pad, float seconds) {
    if (_battle && !_loading)
        _battle->take(pad);
    for (const Event &each : _menuControls.take(pad, seconds, !turnsByMouse()))
        pass(each);
}

void Game::pass(const Event &event) {
    if (_battle && !_loading)
        _battle->handle(event);
    else if (!_loading)
        _shell->handle(event);
}

void Game::update(float seconds) {
    if (_network)
        _network->update();
    // The beats of a battle that has begun since aren't this one's.
    if (Session *session = this->session(); session && session->battle()->number != _number)
        return;
    if (_battle) {
        _battle->update(seconds);
        if (_loading)
            _loading->update(seconds);
        else if (const std::string says = session() ? _network->routerSays() : std::string(); !says.empty())
            _battle->tell("The Internet may not reach this game: " + says);
    } else if (_loading) {
        _loading->update(seconds);
        _shell->sounds().update(seconds);
    } else {
        _shell->update(seconds);
    }
}

Error Game::draw() {
    if (_loading)
        return _loading->draw();
    return _battle ? _battle->draw() : _shell->draw();
}

Error Game::goOn() {
    if (_isTogether)
        return goOnTogether();
    if (_battle)
        return _battle->isLeaving() && !_shell->isLeaving() ? leaveBattle() : Error::success();
    if (_loading) {
        if (!_loading->isOver())
            return Error::success();
        return startBattle();
    }
    if (_shell->isEntering()) {
        const ShellState &state = _shell->state();
        _isTogether = _network && _network->session();
        if (_isTogether && !_network->hosted())
            _missions.assign(1, Mission{});
        else
            _missions.assign(state.missions.begin(), state.missions.end());
        // The scripts say whose side it is after they say what's played.
        _missions.front().side = state.side;
        for (size_t left = state.randomOrder ? _missions.size() : 1; left > 1; --left)
            std::swap(_missions[left - 1], _missions[random::below(_random, left)]);
        startLoading();
    }
    return Error::success();
}

Error Game::goOnTogether() {
    const Session *session = this->session();
    const bool isLeaving = _battle && _battle->isLeaving();
    if (!session || session->problem() != SessionProblem::kNone || (isLeaving && !_shell->isLeaving()))
        return leaveSession();
    if (session->battle()->number != _number || (_battle && _battle->isDone())) {
        // The missions go round for as long as there's a session.
        if (session->isHost()) {
            _missions.push_back(_missions.front());
            _missions.pop_front();
        }
        _battle.reset();
        startLoading();
        return Error::success();
    }
    if (_battle) {
        if (_loading && !_battle->isBehind())
            _loading.reset();
        return Error::success();
    }
    return _loading->isOver() ? startBattle() : Error::success();
}

Error Game::leaveSession() {
    const SessionProblem problem = session() ? session()->problem() : SessionProblem::kLost;
    _battle.reset();
    _loading.reset();
    _network->leave();
    _isTogether = false;
    ShellState state = _shell->leave();
    state.net.wasInGame = true;
    state.net.players.clear();
    if (problem != SessionProblem::kNone) {
        state.error = kNoticeError;
        state.errorText = textOf(state, problem);
    }
    return openMenus(std::move(state));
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
    _shell->state().net.wasInGame = _isTogether;
    if (_isTogether) {
        if (HostSession *host = _network->hosted())
            host->begin(_missions.front().map, uint32_t(_random()));
        _missions.front().map = session()->battle()->map;
        _number = session()->battle()->number;
    }
    openLoading();
}

void Game::openLoading() {
    _loading = std::make_unique<LoadingScreen>(_renderer, _shell->sounds(), _catalog,
                                               _missions.front().map.substr(0, kMapName),
                                               [this](const std::string &key) { return _shell->localize(key); });
}

Error Game::startBattle() {
    _loading.reset();
    ShellState state = _shell->leave();
    _shell.reset();
    _shell = std::make_unique<Shell>(_renderer, _mixer, _catalog, std::move(state), Shell::Place::kBattle);
    if (Error err = _shell->start())
        return err;
    _battle = std::make_unique<BattleGame>(_renderer, _catalog, *_shell, _missions.front(), uint32_t(_random()),
                                           session(), _bindings);
    if (_prepare)
        _prepare(*_battle, _missions.front());
    const Error err = _battle->start();
    if (!err) {
        if (_battle->isBehind()) {
            openLoading();
            _loading->arrive();
        }
        return err;
    }
    // The menus say why.
    _battle.reset();
    if (std::exchange(_isTogether, false))
        _network->leave();
    state = _shell->leave();
    state.error = kNoticeError;
    state.errorText = toUtf16(err.message);
    return openMenus(std::move(state));
}

} // namespace reluva::zero::swbf
