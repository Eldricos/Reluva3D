// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"
#include "engines/gamepp/world/unit_register.h"

#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace reluva::gamepp {

/**
 * The scripts' lists of trees, rocks and houses: many of a few models that
 * only stand there (docs/engines/gamepp/systems/landscape.md).
 */
class TreeCommands {
public:
    /** Gives them to the machine, which this and the others have to outlast. */
    TreeCommands(ScriptMachine &machine, Scene &scene, UnitRegister &units);

    /** The numbers of what shows them, which the scene has to keep. */
    std::set<uint32_t> instances() const;
    /** Drops the lists of objects that are gone. */
    void clean();

    void keep(Snapshot &s) { s(_lists, _next); }

private:
    struct Kind {
        uint32_t model = 0;
        float girth = 0;  ///< How near units come, for one of its own size; 0 for one they walk through.
        float radius = 0; ///< What distances to it are measured to, likewise.
        void keep(Snapshot &s) { s(model, girth, radius); }
    };
    struct Tree {
        Model::Vec3 place{};
        float scale = 1;
        int32_t yaw = 0;
        int32_t kind = 0;
        float fade = 0;
        uint32_t instance = 0;
        void keep(Snapshot &s) { s(place, scale, yaw, kind, fade, instance); }
    };
    struct List {
        uint32_t owner = 0;
        int32_t stage = 0;
        std::vector<Kind> kinds;
        std::vector<Tree> trees;
        void keep(Snapshot &s) { s(owner, stage, kinds, trees); }
    };

    List &listOf(ScriptCall &call);
    void add(List &list, Tree tree);
    const Kind *kindOf(const List &list, const Tree &tree) const;
    void show(List &list);
    void standInWay(const List &list);

    ScriptMachine &_machine;
    Scene &_scene;
    UnitRegister &_units;
    std::map<uint32_t, List> _lists; ///< By the number in the script's own words.
    uint32_t _next = 1;
};

} // namespace reluva::gamepp
