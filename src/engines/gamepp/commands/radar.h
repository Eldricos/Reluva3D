// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/world/landscapes.h"
#include "engines/gamepp/world/radar.h"
#include "engines/gamepp/world/unit_register.h"

#include <cstdint>
#include <string>

namespace reluva::gamepp {

/** The scripts' commands for a mission's radar: docs/engines/gamepp/systems/radar.md. */
class RadarCommands {
public:
    /** Gives them to the machine, which all the others have to outlast. */
    RadarCommands(ScriptMachine &machine, Scene &scene, Landscapes &landscapes, UnitRegister &units);

    /** Puts the radar on its stage, for a picture. */
    void draw() { _radar.draw(_scene, _heights.empty() ? nullptr : _landscapes.heights(_heights)); }

private:
    void addSettings();
    void addPlaces();
    const ScriptResource *resource(uint32_t number) const { return _machine.templates().resource(number); }

    ScriptMachine &_machine;
    Scene &_scene;
    Landscapes &_landscapes;
    Radar _radar;
    std::string _heights; ///< Its landscape's.
};

} // namespace reluva::gamepp
