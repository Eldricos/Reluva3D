// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <string_view>

namespace reluva::newworlds {

// A mission's planet as STNW.exe's planet records give it (0x8294a0, built
// by 0x4ddfc0; docs/engines/newworlds/formats/exe-tables.md#global-tables): its terrain (1 ice, 2 desert,
// 3 volcanic, 4 alpine, 5 red, 6 alien), its sky (1-12: misc.cat's
// mdl/sky/skym and skyb 00-11), its decor sets, its star system's
// model description, the ambient sounds that loop on it (stems in soundArchive's
// stnwsfx/), and its light: the fog's colour, the ambient and the diffuse
// light's (red, green, blue, 0-1).
struct PlanetInfo {
    int number;       // 1-23, as the levels name them
    const char *name; // the star system model's stem ("karazi", "taal")
    int terrain;
    int sky;
    std::array<int, 3> decor;           // decor model, shadow and low-detail set
    const char *systemModel;            // "mdl/solsys/karazi.mdl"
    const char *soundArchive;           // "deswrld.cat"; "" if it has no ambient sounds
    std::array<const char *, 4> sounds; // nullptr past the last
    std::array<float, 3> fog;
    std::array<float, 3> ambient;
    std::array<float, 3> diffuse;
};

// By the planet's number (nullptr for one there isn't), or by a mission's
// short name ("F1": Karazin; nullptr if unknown).
const PlanetInfo *planetInfo(int number);
const PlanetInfo *missionPlanet(std::string_view shortName);

} // namespace reluva::newworlds
