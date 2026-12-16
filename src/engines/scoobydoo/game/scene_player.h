// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/formats/scenes.h"
#include "engines/scoobydoo/formats/scripts.h"
#include "engines/scoobydoo/game/animation_player.h"

#include <cstdint>
#include <deque>
#include <random>
#include <vector>

namespace reluva::scoobydoo {

/**
 * Plays a scene as it is before anyone acts in it: its pictures where
 * they stand, what can be clicked playing its first part, and the
 * characters standing, each animation at its own frames' times. Now and
 * then one of the characters standing plays one of their idle parts, and
 * then stands again
 * (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Playing a scene).
 */
class ScenePlayer {
public:
    ScenePlayer() = default;
    // The players point into _animations.
    ScenePlayer(const ScenePlayer &) = delete;
    ScenePlayer &operator=(const ScenePlayer &) = delete;

    /**
     * Reads scene `index` from `scripts` (as readSceneLayout() does) and starts its animations.
     * @param seed Picks who plays which idle part when, the same each time for the same seed.
     */
    Error open(const ScriptFile &scripts, size_t index, uint32_t seed = 1);
    /** Moves every animation on by `ms` milliseconds. */
    void advance(uint32_t ms);

    const ResourceRef &background() const { return _layout.background; }
    /** What's over the background now, in the order it's drawn: by depth, then as the scene lists it. */
    std::vector<ScenePiece> pieces() const;

private:
    // Has one of the characters standing play an idle part.
    void fidget();

    SceneLayout _layout;
    std::deque<ScriptAnimation> _animations;  // a deque, so the players' pointers into it stay good
    std::vector<AnimationPlayer> _players;    // one for each of the layout's animations, in its order
    std::vector<const SceneActor *> _playing; // the actor each player plays
    std::mt19937 _random;
    uint32_t _sinceFidget = 0; // in milliseconds
};

} // namespace reluva::scoobydoo
