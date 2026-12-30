// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/playthrough.h"

#include <algorithm>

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

Playthrough playedTo(const Level &level, const Recording &run, int ticks) {
    Playthrough played(level);
    Recording::Place at;
    while (played.world().ticks() < ticks && played.world().status() == Status::kPlaying)
        played.tick(run.next(at));
    return played;
}

Replay::Replay(const Level &level, const std::string &run) : _world(level) {
    (void)Recording::parse(run, _run); // one that can't be read is an empty one
}

Reel::Reel(const Level &level, const std::string &run) : _world(level) {
    (void)Recording::parse(run, _run); // one that can't be read is an empty one
    const World start = _world;
    const Proof proof = proveRun(level, run);
    const int held = _run.ticks();
    // A win can be a while after the last move; without one, it's over once the player stands.
    const auto over = [&] {
        return _world.status() != Status::kPlaying || _world.ticks() >= held + kTicksAfter ||
               (!proof.solved && _world.ticks() >= held && _world.ready());
    };
    _interval = std::max(kFirstInterval, (held + kTicksAfter) / int(kMostKeyframes) + 1);
    Recording::Place at;
    while (!over()) {
        if (_world.ticks() % _interval == 0)
            _keyframes.push_back(_world);
        const int moves = _world.moves();
        _world.tick(_run.next(at));
        if (_world.moves() > moves)
            _moves.push_back(_world.ticks() - 1);
    }
    if (_keyframes.empty())
        _keyframes.push_back(start);
    _length = _world.ticks();
    _world = start;
}

void Reel::go(int ticks) {
    ticks = std::clamp(ticks, 0, _length);
    const World &from = _keyframes[std::min(size_t(ticks / _interval), _keyframes.size() - 1)];
    // Going on a little is the usual way, while it's played.
    if (_world.ticks() > ticks || _world.ticks() < from.ticks())
        _world = from;
    Recording::Place at = _run.placeOf(_world.ticks());
    while (_world.ticks() < ticks)
        _world.tick(_run.next(at));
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
