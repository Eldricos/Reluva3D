// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Generated from reluva-tool exe-dump's planets and levels (STNW.exe's
// planet records and each level's planet number); colours in memory order,
// taken as red, green, blue.

#include "engines/newworlds/game/planet_data.h"

#include <algorithm>
#include <cctype>

namespace reluva::newworlds {

namespace {

constexpr PlanetInfo kPlanets[] = {
    {1, "karazi", 1, 1, {1, 1, 1}, "mdl/solsys/karazi.mdl", "", {}, {0.7450f, 0.8310f, 0.8940f}, {0.2100f, 0.2300f, 0.2100f}, {0.7500f, 0.7500f, 0.7500f}},
    {2, "taal", 6, 3, {6, 6, 6}, "mdl/solsys/taal.mdl", "alnwrld.cat", {"mrwind1", "mrwind2", "mrwind3"}, {0.6196f, 0.5020f, 0.3451f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {3, "sakunt", 5, 12, {5, 5, 5}, "mdl/solsys/sakunt.mdl", "redwrld.cat", {"steam1", "steam2", "steam3"}, {0.5400f, 0.4700f, 0.4500f}, {0.2400f, 0.2500f, 0.2600f}, {0.5400f, 0.5600f, 0.5800f}},
    {4, "jeddar", 2, 2, {2, 2, 2}, "mdl/solsys/jeddar.mdl", "deswrld.cat", {"dgust1", "dgust2", "dgust3"}, {0.6863f, 0.5686f, 0.4706f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {5, "ixion", 3, 4, {3, 3, 3}, "mdl/solsys/ixion.mdl", "vlcwrld.cat", {"lavafl", "lavasp"}, {0.5503f, 0.5183f, 0.4801f}, {0.2100f, 0.2300f, 0.2100f}, {0.2500f, 0.2500f, 0.2500f}},
    {6, "taphet", 6, 7, {6, 6, 6}, "mdl/solsys/taphet.mdl", "alnwrld.cat", {"mrwind1", "mrwind2", "mrwind3"}, {0.6196f, 0.5020f, 0.3451f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {7, "fico", 4, 5, {4, 4, 4}, "mdl/solsys/fico.mdl", "alpwrld.cat", {"crix1", "crix2", "crix3"}, {0.5647f, 0.5908f, 0.5412f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {8, "mazika", 1, 10, {1, 1, 1}, "mdl/solsys/mazika.mdl", "", {}, {0.7450f, 0.8310f, 0.8940f}, {0.2100f, 0.2300f, 0.2100f}, {0.7500f, 0.7500f, 0.7500f}},
    {9, "gestas", 3, 8, {3, 3, 3}, "mdl/solsys/gestas.mdl", "vlcwrld.cat", {"lavafl", "lavasp"}, {0.5503f, 0.5183f, 0.4801f}, {0.2100f, 0.2300f, 0.2100f}, {0.2500f, 0.2500f, 0.2500f}},
    {10, "jotunh", 5, 12, {5, 5, 5}, "mdl/solsys/jotunh.mdl", "redwrld.cat", {"steam1", "steam2", "steam3"}, {0.5400f, 0.4700f, 0.4500f}, {0.2100f, 0.2300f, 0.2100f}, {0.4500f, 0.6300f, 0.5500f}},
    {11, "ap173", 4, 5, {4, 4, 4}, "mdl/solsys/ap173.mdl", "alpwrld.cat", {"crix1", "crix2", "crix3"}, {0.5647f, 0.5908f, 0.5412f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {12, "bursai", 1, 1, {1, 1, 1}, "mdl/solsys/bursai.mdl", "", {}, {0.7450f, 0.8310f, 0.8940f}, {0.2100f, 0.2300f, 0.2100f}, {0.7500f, 0.7500f, 0.7500f}},
    {13, "alfadi", 6, 3, {6, 6, 6}, "mdl/solsys/alfadi.mdl", "alnwrld.cat", {"mrwind1", "mrwind2", "mrwind3"}, {0.6196f, 0.5020f, 0.3451f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {14, "durac", 4, 5, {4, 4, 4}, "mdl/solsys/durac.mdl", "alpwrld.cat", {"crix1", "crix2", "crix3"}, {0.5647f, 0.5908f, 0.5412f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {15, "tancre", 5, 12, {5, 5, 5}, "mdl/solsys/tancre.mdl", "redwrld.cat", {"steam1", "steam2", "steam3"}, {0.5400f, 0.4700f, 0.4500f}, {0.2100f, 0.2300f, 0.2100f}, {0.4500f, 0.6300f, 0.5500f}},
    {16, "hrimfr", 1, 10, {1, 1, 1}, "mdl/solsys/hrimfr.mdl", "", {}, {0.7450f, 0.8310f, 0.8940f}, {0.2100f, 0.2300f, 0.2100f}, {0.7500f, 0.7500f, 0.7500f}},
    {17, "tariko", 2, 2, {2, 2, 2}, "mdl/solsys/tariko.mdl", "deswrld.cat", {"dgust1", "dgust2", "dgust3"}, {0.6863f, 0.5686f, 0.4706f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {18, "pellio", 3, 4, {3, 3, 3}, "mdl/solsys/pellio.mdl", "vlcwrld.cat", {"lavafl", "lavasp"}, {0.5503f, 0.5183f, 0.4801f}, {0.2100f, 0.2300f, 0.2100f}, {0.2500f, 0.2500f, 0.2500f}},
    {19, "luperc", 2, 11, {2, 2, 2}, "mdl/solsys/luperc.mdl", "deswrld.cat", {"dgust1", "dgust2", "dgust3"}, {0.6863f, 0.5686f, 0.4706f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {20, "tybalt", 4, 6, {4, 4, 4}, "mdl/solsys/tybalt.mdl", "alpwrld.cat", {"crix1", "crix2", "crix3"}, {0.5647f, 0.5908f, 0.5412f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
    {21, "fthorc", 3, 8, {3, 3, 3}, "mdl/solsys/fthorc.mdl", "vlcwrld.cat", {"lavafl", "lavasp"}, {0.5503f, 0.5183f, 0.4801f}, {0.2100f, 0.2300f, 0.2100f}, {0.2500f, 0.2500f, 0.2500f}},
    {22, "bezouk", 5, 12, {5, 5, 5}, "mdl/solsys/bezouk.mdl", "redwrld.cat", {"steam1", "steam2", "steam3"}, {0.5400f, 0.4700f, 0.4500f}, {0.2300f, 0.2100f, 0.2100f}, {0.6300f, 0.4500f, 0.6300f}},
    {23, "cadimu", 6, 7, {6, 6, 6}, "mdl/solsys/cadimu.mdl", "alnwrld.cat", {"mrwind1", "mrwind2", "mrwind3"}, {0.6196f, 0.5020f, 0.3451f}, {0.2100f, 0.2300f, 0.2100f}, {0.6300f, 0.4500f, 0.5200f}},
};

struct MissionPlanet {
    const char *mission;
    int planet;
};
constexpr MissionPlanet kMissionPlanets[] = {
    {"CD1", 2}, {"CD2", 1}, {"C1", 7}, {"C4", 7}, {"C5", 7}, {"C6", 7},
    {"C7", 7}, {"C8", 7}, {"C9", 20}, {"C10", 2}, {"C11", 1}, {"E1", 2},
    {"E2", 18}, {"E3", 5}, {"F1", 1}, {"MarkL1", 1}, {"F2", 4}, {"F3", 7},
    {"F8", 14}, {"F12", 20}, {"F14", 20}, {"J1", 8}, {"J2", 10}, {"J3", 11},
    {"J4", 13}, {"J6", 18}, {"J7", 19}, {"J8", 23}, {"J9", 23}, {"D1", 7},
    {"D2", 8}, {"D3", 18}, {"D4", 19}, {"D5", 23}, {"D6", 10}, {"K1", 2},
    {"K2", 5}, {"K7", 12}, {"K8", 15}, {"K12", 21}, {"K14", 21}, {"Test", 3},
    {"R1", 3}, {"R2", 6}, {"R8", 16}, {"R9", 17}, {"R12", 22}, {"R14", 22},
};

} // namespace

const PlanetInfo *planetInfo(int number) {
    for (const PlanetInfo &p : kPlanets)
        if (p.number == number)
            return &p;
    return nullptr;
}

const PlanetInfo *missionPlanet(std::string_view shortName) {
    for (const MissionPlanet &m : kMissionPlanets) {
        const std::string_view name = m.mission;
        if (name.size() == shortName.size() &&
            std::equal(name.begin(), name.end(), shortName.begin(), [](char a, char b) {
                return std::toupper(static_cast<unsigned char>(a)) == std::toupper(static_cast<unsigned char>(b));
            }))
            return planetInfo(m.planet);
    }
    return nullptr;
}

} // namespace reluva::newworlds
