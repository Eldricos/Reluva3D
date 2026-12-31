// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/script/machine.h"

#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace reluva::gamepp {

/** The scripts' commands that put things on the screen, done on a scene. */
class PictureCommands {
public:
    /** Gives them to the machine, which this and `scene` have to outlast. */
    PictureCommands(ScriptMachine &machine, Scene &scene);

    /**
     * Takes away what no object's variable has any more, as the original
     * does by counting them. Between steps only.
     */
    void clearUnused();

private:
    void addStages();
    void addLights();
    void addMaterials();
    void addFlats();
    void addTexts();
    void addInstances();
    /** The number at a part goes to a new thing, whatever it was before. */
    static void give(ScriptCall &call, size_t word, uint32_t number) { *call.at(word) = number; }
    std::string fileOf(uint32_t resource) const;
    std::string pathOf(uint32_t resource) const;
    void collect(uint32_t type, std::set<uint32_t> &out, uint32_t at = 0);

    ScriptMachine &_machine;
    Scene &_scene;
    std::map<std::pair<const ScriptTemplate *, uint32_t>, std::vector<ScriptSlot>> _slots; ///< By type.
};

} // namespace reluva::gamepp
