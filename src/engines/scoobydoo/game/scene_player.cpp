// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A scene's animations played over time
// (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Playing a scene).

#include "engines/scoobydoo/game/scene_player.h"

#include <algorithm>

namespace reluva::scoobydoo {

namespace {

// How often one of the characters standing plays an idle part: the game
// shows one about every five seconds *(guessed)*.
constexpr uint32_t kFidgetEvery = 5000;

} // namespace

Error ScenePlayer::open(const ScriptFile &scripts, size_t index, uint32_t seed) {
    _players.clear();
    _playing.clear();
    _animations.clear();
    _random.seed(seed);
    _sinceFidget = 0;
    if (Error e = readSceneLayout(scripts, index, _layout))
        return e;
    for (const SceneActor &a : _layout.actors) {
        if (a.animation < 0)
            continue;
        ScriptAnimation &animation = _animations.emplace_back();
        if (Error e = scripts.readAnimation(size_t(a.animation), animation))
            return e;
        _playing.push_back(&a);
        if (Error e = _players.emplace_back(animation).play(a.mark))
            return e;
    }
    return {};
}

void ScenePlayer::advance(uint32_t ms) {
    // In steps that end where a fidget is due, so it starts on time.
    while (ms > 0) {
        const uint32_t step = std::min(ms, kFidgetEvery - _sinceFidget);
        for (size_t i = 0; i < _players.size(); ++i) {
            AnimationPlayer &p = _players[i];
            p.advance(step);
            if (p.finished() && _playing[i]->character)
                (void)p.play(kStandingMark);
        }
        ms -= step;
        _sinceFidget += step;
        if (_sinceFidget == kFidgetEvery) {
            _sinceFidget = 0;
            fidget();
        }
    }
}

void ScenePlayer::fidget() {
    std::vector<size_t> standing;
    for (size_t i = 0; i < _players.size(); ++i)
        if (_playing[i]->character && _players[i].mark() == kStandingMark)
            standing.push_back(i);
    if (standing.empty())
        return;
    const size_t who = standing[_random() % standing.size()];
    const auto part = uint16_t(kFirstIdleMark + _random() % (kLastIdleMark - kFirstIdleMark + 1));
    // A character without that part stands on.
    if (_players[who].play(part))
        (void)_players[who].play(kStandingMark);
}

std::vector<ScenePiece> ScenePlayer::pieces() const {
    std::vector<ScenePiece> out;
    auto next = _players.begin();
    for (const SceneActor &a : _layout.actors) {
        if (a.animation < 0) {
            out.push_back({a.picture, a.x, a.y, a.depth, a.from});
            continue;
        }
        for (const ShownLayer &l : (next++)->shown())
            out.push_back({l.picture, l.x + a.x, l.y + a.y, a.depth, a.from});
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const ScenePiece &a, const ScenePiece &b) { return a.depth < b.depth; });
    return out;
}

} // namespace reluva::scoobydoo
