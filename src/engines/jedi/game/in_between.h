// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/mission.h"
#include "engines/jedi/world/scene.h"
#include "engines/jedi/world/view.h"

#include <deque>
#include <vector>

namespace reluva::jedi {

/**
 * A mission's scene on the way from one of its frames to the next, for
 * pictures that are drawn more often than it has frames
 * (docs/engines/jedi/games/darkforces/systems/drawing.md).
 */
class InBetween {
public:
    explicit InBetween(const Mission &mission) : _scene(mission.scene()), _camera(mission.camera()), _to(_camera) {}

    /** Takes on a frame just run: the scene goes there from the frame before. */
    void take(const Mission &mission);
    /** Puts all that moves so far on the way, from 0 to 1. */
    void moveTo(double part);

    const Scene &scene() const { return _scene; }
    const Camera &camera() const { return _camera; }

    /** A number so far on the way between two. */
    static Fixed between(Fixed from, Fixed to, double part);

private:
    struct Move {
        Fixed *at; // in _scene
        Fixed from;
        Fixed to;
    };

    void move(Fixed &at, Fixed from);
    void takeSector(SceneSector &now, const SceneSector &before);
    void takeObject(SceneObject &now, const SceneObject &before);

    Scene _scene;
    std::vector<SceneSector> _sectorsBefore;
    std::deque<SceneObject> _objectsBefore;
    std::vector<Move> _moves;
    Camera _camera;
    Camera _from;
    Camera _to;
};

} // namespace reluva::jedi
