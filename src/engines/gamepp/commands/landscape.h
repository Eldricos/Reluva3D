// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"
#include "engines/gamepp/world/landscapes.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>

namespace reluva::gamepp {

/**
 * The scripts' commands for the ground and the sky: the land's model and
 * maps, and the sky's domes (docs/engines/gamepp/systems/landscape.md).
 */
class LandscapeCommands {
public:
    /** Gives them to the machine, which this and the rest have to outlast. */
    LandscapeCommands(ScriptMachine &machine, Scene &scene, Landscapes &landscapes);

    /** Puts the domes round the camera, for the picture to come. */
    void drawSky();

    void keep(Snapshot &s) { s(_domes); }

private:
    /** Part of a dome, ahead of the camera, under a picture that stays where it is in the world. */
    struct Dome {
        int32_t rings = 0;
        float height = 0;
        float radius = 0;
        float tiles = 1; ///< How many times its picture goes into the radius.
        uint32_t object = 0;
        uint32_t material = 0;
        uint32_t instance = 0;
        uint32_t by = 0; ///< The script object that has its Sky,
        size_t at = 0;   ///< and where in its data.
        void keep(Snapshot &s) { s(rings, height, radius, tiles, object, material, instance, by, at); }
    };

    void addMaps();
    void addSky();
    void shape(const Dome &dome, std::span<const uint32_t> sky);
    std::string pathOf(uint32_t resource) const;

    ScriptMachine &_machine;
    Scene &_scene;
    Landscapes &_landscapes;
    std::map<uint32_t, Dome> _domes; ///< By instance.
};

} // namespace reluva::gamepp
