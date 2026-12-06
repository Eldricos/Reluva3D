// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/game/game_state.h"

#include "common/text.h"

#include <algorithm>
#include <utility>

namespace reluva::botf {

namespace {

// result.lst's contents for a task force and a ship.
constexpr int kTaskForceResult = 4;
constexpr int kShipResult = 5;

} // namespace

GameState::GameState(SavedGame game) : _game(std::move(game)) {
}

Error GameState::load(const std::filesystem::path &path, GameState &out) {
    SavedGame game;
    if (Error err = readSavedGame(path, game))
        return err;
    SaveFiles files;
    if (Error err = files.open(path))
        return err;
    out = GameState(std::move(game));
    out._files = std::move(files);
    out._fromSave = true;
    return Error::success();
}

Error GameState::save(const std::filesystem::path &path) const {
    if (!_fromSave)
        return Error::fail("the game wasn't read from a saved game, so there's nothing to write it into");
    // The game names each save after its file, in lower case (in every
    // save seen, though a fresh install's empty slots are Game4.sav ...).
    SavedGame game = _game;
    game.summary.name = text::toLower(path.filename().string());
    SaveFiles files = _files;
    if (Error err = writeSavedGame(game, files))
        return Error::fail(path.string() + ": " + err.message);
    return files.write(path);
}

int GameState::player() const {
    return std::clamp(_game.summary.empire, 0, 4);
}

bool GameState::onGrid(int x, int y) const {
    return x >= 0 && y >= 0 && x < _game.galaxy.width && y < _game.galaxy.height;
}

const SavedSystem *GameState::systemAt(int x, int y) const {
    if (!onGrid(x, y))
        return nullptr;
    const int s = _game.galaxy.at(x, y).system;
    return s >= 0 && size_t(s) < _game.galaxy.systems.size() ? &_game.galaxy.systems[size_t(s)] : nullptr;
}

const SavedStellarObject *GameState::stellarObjectAt(int x, int y) const {
    if (!onGrid(x, y))
        return nullptr;
    const int o = _game.galaxy.at(x, y).stellarObject;
    return o >= 0 && size_t(o) < _game.galaxy.stellarObjects.size() ? &_game.galaxy.stellarObjects[size_t(o)] : nullptr;
}

std::vector<const SavedTaskForce *> GameState::taskForcesAt(int x, int y) const {
    std::vector<const SavedTaskForce *> out;
    for (const SavedTaskForce &t : _game.taskForces)
        if (t.x == x && t.y == y)
            out.push_back(&t);
    return out;
}

std::vector<const SavedOutpost *> GameState::outpostsAt(int x, int y) const {
    std::vector<const SavedOutpost *> out;
    if (!onGrid(x, y))
        return out;
    const int number = y * _game.galaxy.width + x;
    for (const SavedOutpost &o : _game.galaxy.outposts)
        if (o.sector == number)
            out.push_back(&o);
    return out;
}

const SavedShip *GameState::ship(int id) const {
    const auto it =
        std::find_if(_game.ships.begin(), _game.ships.end(), [&](const SavedShip &s) { return s.id == id; });
    return it == _game.ships.end() ? nullptr : &*it;
}

bool GameState::mayEnter(int empire, int x, int y) const {
    if (!onGrid(x, y))
        return false;
    if (empire < 0 || empire >= int(_game.empires.size()))
        return true;
    const SavedEmpire &e = _game.empires[size_t(empire)];
    const uint16_t claims = _game.galaxy.at(x, y).claims;
    for (int other = 0; other < int(e.territoryAccess.size()); ++other)
        if (other != empire && (claims >> other & 1) && !e.territoryAccess[size_t(other)])
            return false;
    return true;
}

int GameState::systemToShow(int empire, int x, int y) const {
    const auto held = [&](int system) {
        return system >= 0 && size_t(system) < _game.galaxy.systems.size() &&
               _game.galaxy.systems[size_t(system)].controllingRace == empire;
    };
    if (const SavedSystem *here = systemAt(x, y); here && held(_game.galaxy.at(x, y).system))
        return _game.galaxy.at(x, y).system;
    if (empire >= 0 && size_t(empire) < _game.races.size() && held(_game.races[size_t(empire)].homeSystem))
        return _game.races[size_t(empire)].homeSystem;
    for (size_t i = 0; i < _game.galaxy.systems.size(); ++i)
        if (held(int(i)))
            return int(i);
    return -1;
}

int GameState::eventCount(int empire) const {
    // The empire's results, but for a new game's own fleets (a task force's
    // or a ship's, with an event value of 0): as the galaxy screen's panel
    // counts them (docs/engines/botf/systems/galaxy-screen.md).
    int count = 0;
    for (const SavedResult &r : _game.results)
        if (r.race == empire && !(r.eventValue == 0 && (r.content == kTaskForceResult || r.content == kShipResult)))
            ++count;
    return count;
}

} // namespace reluva::botf
