// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// edifice.bst in stbof.res: the buildings, by their numbers, with what the
// game's screens show of them; and edifbnft.bst, the wordings of what they
// make (docs/engines/botf/formats/tables.md).

namespace reluva::botf {

/** The group of the buildings outside the main lines. */
constexpr int kOtherGroup = 34;
/** edifice.bst's "any system" and "no planet needed". */
///@{
constexpr int kAnySystem = 9;
constexpr int kNoPlanet = 8;
///@}

/** A kind of building, as edifice.bst describes it. */
struct BuildingKind {
    int number = -1;        // its own number, as saves give it
    std::string name;       // "Type 2 Automated Farm"
    std::string plural;     // "Type 2 Automated Farms"
    std::string picture;    // its pictures' name: "gsf4", whose 60x50 one is gsf4_60.tga
    int outputType = 0;     // its output's wording in edifbnft.bst: 0 " Food", 13 " Industry" ...
    int energyCost = 0;     // the energy it uses switched on, a turn
    int category = 0;       // 0 research, 1 industry, 2 food, 3 energy, 4 defense
    int upgradeOf = -1;     // the building it replaces, or -1
    int level = 0;          // the technology level it needs: 1 for a Type 1 farm
    int group = 0;          // its line (farms, factories ...) by race; kOtherGroup for the rest
    int buildLimit = 0;     // 0 none, 1 one in a system, 2 one in an empire
    int buildCost = 0;      // in industry
    int populationCost = 0; // the people it takes to run, a turn
    int raceBarred = 0;     // a bit for each major race that can't build it, race.rst's order
    uint64_t residents = 0; // a bit for each race of which some must live in the system; all of them for none
    int status = 0;         // the system it needs: 0 a home system, 9 any (the others aren't used yet)
    int planet = 0;         // the planet type the system needs, 11 dilithium; 8 for none
    /** What one makes a turn, by race.rst's major races, then one more. */
    std::array<int, 6> output{};
};

/** edifice.bst's buildings, and edifbnft.bst's wordings of their output. */
class Buildings {
public:
    /** Reads the file; fails if its records or its table of them don't fit. */
    Error load(const std::vector<uint8_t> &data);
    /** The building with this number, or null. */
    const BuildingKind *find(int number) const;
    /** Reads edifbnft.bst; fails if its strings or their offsets don't fit. */
    Error loadBenefits(const std::vector<uint8_t> &data);
    /** The wording of an output type, " Food" or "% ground defense"; empty if there's none. */
    std::string benefit(int outputType) const;

private:
    std::vector<BuildingKind> _kinds;   // by number
    std::vector<std::string> _benefits; // by output type
};

} // namespace reluva::botf
