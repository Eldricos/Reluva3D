// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>

namespace reluva::gamepp {

/**
 * The scripts' commands for models: the objects that instances show, some
 * of them drawn by the scripts themselves, their animations and materials,
 * and where their mounts are (docs/engines/gamepp/systems/scene.md).
 */
class ModelCommands {
public:
    /** Gives them to the machine, which this and `scene` have to outlast. */
    ModelCommands(ScriptMachine &machine, Scene &scene);

    /** Has the scripts draw the shapes that are theirs, for the picture to come. */
    void drawShapes();

    void keep(Snapshot &s) { s(_drawings); }

private:
    /** The events of the one that draws an object. */
    struct Drawing {
        uint32_t by = 0; ///< A script object's id.
        std::string newFrame;
        std::string corners;
        std::string lines;
        void keep(Snapshot &s) { s(by, newFrame, corners, lines); }
    };

    void addObjects();
    void addMotions();
    void addInstances();
    void addPlaces();
    void addShapes();
    void addMaterials();
    std::string pathOf(uint32_t resource) const;
    /** How many of `stride` words there are from a value on, of the `most` asked for: arrays end with their object. */
    static uint32_t rowsAt(const ScriptCall &call, const uint32_t *from, uint32_t stride, uint32_t most);
    void draw(Scene::Object &object, Drawing &drawing);

    ScriptMachine &_machine;
    Scene &_scene;
    std::map<uint32_t, Drawing> _drawings; ///< By object.
    /** What the event that's running fills. */
    ///@{
    ShapeCorners *_corners = nullptr;
    ShapeLines *_lines = nullptr;
    uint32_t _count = 0;
    bool _changed = false;
    ///@}
};

} // namespace reluva::gamepp
