// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// A side's named selection sets, in its level's order (STNW.exe's level
// setup, the names it passes to 0x5a6a7e). The level's objects name the set
// they start in (SidePlacement::label, the name as the scripts write it:
// lower case, hyphens). A name starting with "~" is the script's own.
const std::vector<std::string>* selectionSets(std::string_view mission, int slot);

// The scripts' spelling of a set's name: "~Supply vehicle 1" as
// "supply-vehicle-1".
std::string selectionSetLabel(std::string_view name);

// The set the game shows as a mission starts (its HUD builder, 0x5292f4):
// the player's sets in order, empty ones and "~" ones skipped, each pushed
// in turn into NEW WORLDS and the groups' history; so the last shown is the
// last of them with a member. `members(label)` counts a set's objects.
// Empty if none has.
template <typename Count>
std::string startingSelectionSet(std::string_view mission, int slot, Count&& members) {
    const std::vector<std::string>* sets = selectionSets(mission, slot);
    std::string last;
    if (sets)
        for (const std::string& n : *sets)
            if (!n.empty() && n[0] != '~' && members(selectionSetLabel(n)) > 0)
                last = selectionSetLabel(n);
    return last;
}

} // namespace reluva::newworlds
