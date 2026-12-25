// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/playthrough.h"

namespace reluva::tilepuzzle {

namespace {

// The largest level is some 80 KB a copy.
constexpr size_t kMostKeyframes = 64;
constexpr int kFirstInterval = 2 * kTicksPerSecond;

} // namespace

Playthrough::Playthrough(const Level &level) : _world(level), _keyframes{_world}, _interval(kFirstInterval) {
}

void Playthrough::tick(Direction held) {
    const int at = _world.ticks();
    const int moves = _world.moves();
    _world.tick(held);
    if (_world.ticks() == at)
        return; // it's over
    _recording.add(held);
    if (_world.moves() > moves)
        _moves.push_back(at);
    if (_world.ticks() - _keyframes.back().ticks() < _interval)
        return;
    if (_keyframes.size() == kMostKeyframes) {
        // Every second one goes, so that a long game takes no more room, only longer to go back in.
        for (size_t i = 1; i < kMostKeyframes / 2; ++i)
            _keyframes[i] = _keyframes[i * 2];
        _keyframes.erase(_keyframes.begin() + kMostKeyframes / 2, _keyframes.end());
        _interval *= 2;
    }
    _keyframes.push_back(_world);
}

bool Playthrough::rewind() {
    if (_world.ticks() == 0)
        return false;
    int to = 0;
    if (!_moves.empty()) {
        to = _moves.back();
        _moves.pop_back();
    }
    while (_keyframes.back().ticks() > to)
        _keyframes.pop_back();
    _world = _keyframes.back();
    _recording.cut(to);
    Recording::Place at = _recording.placeOf(_world.ticks());
    while (_world.ticks() < to)
        _world.tick(_recording.next(at));
    return true;
}

Replay::Replay(const Level &level, const std::string &run) : _world(level) {
    (void)Recording::parse(run, _run); // one that can't be read is an empty one
}

std::vector<Mover> playerPath(const Level &level, const std::string &run) {
    Replay replay(level, run);
    std::vector<Mover> path{replay.world().player()};
    for (int left = proveRun(level, run).ticks; left > 0; --left) {
        replay.tick();
        path.push_back(replay.world().player());
    }
    return path;
}

} // namespace reluva::tilepuzzle
