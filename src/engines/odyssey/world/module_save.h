// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Which modules the game keeps as they were left, by modulesave.2da: a
// module kept is found again as it was when the player comes back, until
// a module entered drops its save group.

#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/world/world.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace reluva::odyssey {

/** A module's row of modulesave.2da, by its label. */
struct ModuleSaveRow {
    /** IncludeInSave: whether the module is kept when left; so too with no table or row (0x4b1970). */
    bool include = true;
    /** SaveGroup: the group the module is kept in; none if the cell is empty. */
    std::optional<int> group;
    /** DeleteSaveGroupOnEnter: the group entering the module drops; none if the cell is empty. */
    std::optional<int> dropsGroup;
};

/** `module`'s row; the default one if `table` has no row of that label. */
ModuleSaveRow moduleSaveRow(const TwoDA &table, std::string_view module);

/**
 * Takes out of `modules` each one whose row is in save group `group`, by
 * the row's ModuleName, as entering a module that drops it does (0x4b1c10).
 */
void dropSaveGroup(const TwoDA &table, int group, std::map<std::string, World::ModuleState> &modules);

} // namespace reluva::odyssey
