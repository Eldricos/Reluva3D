// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/stage.h"
#include "engines/jedi/world/turns.h"

#include <cstddef>
#include <list>

namespace reluva::jedi {

/**
 * The things that go along paths of files, ships mostly
 * (docs/engines/jedi/games/darkforces/formats/vue.md).
 */
class Flights {
public:
    /** Starts all that the scene has. */
    explicit Flights(Stage &stage);

    void run();
    /** Has those in a sector that wait there set off. */
    void wake(int sector);

private:
    struct Flight {
        Flight(Stage &stage, const ScenePath &path) : path(path), turns(stage.clock) {}

        const ScenePath &path;
        Turns turns;
    };

    Task fly(Flight &flight);
    /** Puts an object where a step has it. @param isKnown Whether its sector is, from which it's followed. */
    void place(int object, const ScenePath::Step &step, bool isKnown);

    Stage &_stage;
    std::list<Flight> _flights;
};

} // namespace reluva::jedi
