// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/script/machine.h"

#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace reluva::gamepp {

/**
 * The numbers that scripts' variables have of things kept elsewhere. What
 * no variable has any more can go, as the original tells by counting.
 */
class HeldNumbers {
public:
    explicit HeldNumbers(ScriptMachine &machine) : _machine(machine) {}

    /** Those in every object's variables of a type. @param at The word of one that has it. */
    void collect(uint32_t type, std::set<uint32_t> &out, uint32_t at = 0);

private:
    ScriptMachine &_machine;
    std::map<std::pair<const ScriptTemplate *, uint32_t>, std::vector<ScriptSlot>> _slots; ///< By type.
};

} // namespace reluva::gamepp
