// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/commands/held.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"
#include "engines/gamepp/world/emitter.h"
#include "engines/gamepp/world/weather.h"

#include <cstdint>
#include <map>

namespace reluva::gamepp {

/** The scripts' commands for smoke, dust, sparks, snow and rain: docs/engines/gamepp/systems/particles.md. */
class ParticleCommands {
public:
    /** Gives them to the machine, which this and `scene` have to outlast. */
    ParticleCommands(ScriptMachine &machine, Scene &scene);

    /** Takes away the emitters that no object has any more. Between steps only. */
    void clearUnused();
    /** Puts the particles on their stages, for a picture. */
    void draw();
    /** All there are. */
    size_t count() const;

    void keep(Snapshot &s) { s(_emitters, _weathers, _next, _chance); }

private:
    void addEmitters();
    void addStages();
    void addWeather();
    /** The one a variable has; it gets a new one if it has none. */
    Emitter &emitter(uint32_t *variable);
    Weather &weather(uint32_t *variable);

    ScriptMachine &_machine;
    Scene &_scene;
    HeldNumbers _held;
    std::map<uint32_t, Emitter> _emitters;
    std::map<uint32_t, Weather> _weathers;
    uint32_t _next = 1; ///< For both.
    EmitterChance _chance;
};

} // namespace reluva::gamepp
