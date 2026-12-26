// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/stage.h"

#include <list>

namespace reluva::jedi {

/** What has the logic UPDATE: it turns, falls, and goes along with moving floors and water (0x8ae8c). */
class Drifters {
public:
    explicit Drifters(Stage &stage) : _stage(stage) {}

    void start(int object) { _drifters.push_back({object, {}}); }
    void run();
    /** To be called before an object goes. */
    void forget(int object);

private:
    struct Drifter {
        int object;
        Vector3 speed; // a second
    };

    void goAlong(Drifter &drifter);
    void fall(Drifter &drifter, Fixed floor);
    void turn(SceneObject &object) const;

    Stage &_stage;
    std::list<Drifter> _drifters;
};

} // namespace reluva::jedi
