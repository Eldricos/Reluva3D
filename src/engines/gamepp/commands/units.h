// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"
#include "engines/gamepp/world/landscapes.h"
#include "engines/gamepp/world/unit_motion.h"
#include "engines/gamepp/world/unit_register.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva::gamepp {

/**
 * The scripts' commands for a mission's units: what marks them, lists of
 * them, the register of where they are, and moving them
 * (docs/engines/gamepp/systems/units.md, movement.md).
 */
class UnitCommands {
public:
    /** Gives them to the machine, which this and `landscapes` have to outlast. */
    UnitCommands(ScriptMachine &machine, Landscapes &landscapes);

    UnitRegister &units() { return _units; }
    /** Drops what's kept for objects that are gone. */
    void clean();

    void keep(Snapshot &s);

private:
    struct Listed {
        std::array<float, 3> place{};
        uint32_t id = 0;
        int32_t side = 0;
        float radius = 0;
        void keep(Snapshot &s) { s(place, id, side, radius); }
    };
    /** What a list that a script has holds; the script's own words only count it, and have its number. */
    struct List {
        uint32_t owner = 0;
        std::vector<Listed> units;
        void keep(Snapshot &s) { s(owner, units); }
    };
    using Matches = std::function<bool(uint32_t id)>;

    void addFlags();
    void addLists();
    void addRegister();
    void addSides();
    void addSearches();
    void addMoving();
    void addWeights();
    void addTurrets();
    List &listAt(const ScriptCall &call, uint32_t *words);
    /** Whether an object is marked as a TemplateFlag says. */
    bool isMarked(uint32_t id, const uint32_t *flags);
    Matches marked(const uint32_t *flags);
    UnitMotion::Ground groundOf(const uint32_t *move);
    std::string pathOf(uint32_t resource) const;
    uint64_t frame() const;

    ScriptMachine &_machine;
    Landscapes &_landscapes;
    UnitRegister _units;
    UnitMotion _motion;
    std::map<uint32_t, List> _lists;
    uint32_t _nextList = 1;
    std::string _mapPath; ///< What the register was started with.
};

} // namespace reluva::gamepp
