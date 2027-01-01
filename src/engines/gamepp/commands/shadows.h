// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"
#include "engines/gamepp/world/landscapes.h"
#include "engines/gamepp/world/shadows.h"

#include <string>

namespace reluva::gamepp {

/** The scripts' commands for what's under units on the ground: docs/engines/gamepp/systems/shadows.md. */
class ShadowCommands {
public:
    /** Gives them to the machine, which all the others have to outlast. */
    ShadowCommands(ScriptMachine &machine, Scene &scene, Landscapes &landscapes);

    /** Puts them on their stage, for a picture. */
    void draw() { _shadows.draw(_scene, ground()); }
    /** What they lie on; nullptr for none yet. */
    const HeightMap *ground() { return _heights.empty() ? nullptr : _landscapes.heights(_heights); }

    void keep(Snapshot &s) { s(_shadows, _heights); }

private:
    Scene &_scene;
    Landscapes &_landscapes;
    Shadows _shadows;
    std::string _heights; ///< The landscape's file.
};

} // namespace reluva::gamepp
