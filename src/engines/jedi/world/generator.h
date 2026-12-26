// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/actors.h"
#include "engines/jedi/world/loner.h"

#include <cstdint>
#include <vector>

namespace reluva::jedi {

/** A place where enemies come from while the player doesn't see it (0x338f4). */
class Generator : public Loner {
public:
    Generator(Stage &stage, const Arms &arms, Actors &actors, int number);

    void miss(int object) override;

protected:
    Task live() override;

private:
    /** Makes one, if this is a time for it. */
    void make();
    /** Takes away a body the player doesn't see (0x33a38). */
    void clearBody();

    Actors &_actors;
    SceneSource _source;
    uint32_t _interval;
    int _left; // to make; it has no end below 0
    bool _isOn;
    std::vector<int> _alive; // the objects of those it has made
};

} // namespace reluva::jedi
