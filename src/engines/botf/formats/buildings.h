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

/** A kind of building, as edifice.bst describes it. */
struct BuildingKind {
    int number = -1;     // its own number, as saves give it
    std::string name;    // "Type 2 Automated Farm"
    std::string plural;  // "Type 2 Automated Farms"
    std::string picture; // its pictures' name: "gsf4", whose 60x50 one is gsf4_60.tga
    int outputType = 0;  // its output's wording in edifbnft.bst: 0 " Food", 13 " Industry" ...
    int energyCost = 0;  // the energy it uses switched on, a turn
    int category = 0;    // 0 research, 1 industry, 2 food, 3 energy, 4 defense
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
