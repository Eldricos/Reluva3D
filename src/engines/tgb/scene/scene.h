// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/interface.h"
#include "engines/tgb/scene/placement.h"
#include "engines/tgb/scene/scene_object.h"

#include <cstdint>
#include <vector>

namespace reluva::tgb {

class Scenes;

/** t2dSceneGraph: a room, and what's in it. */
class Scene : public SetObject {
public:
    Scene(Name className, Scenes &scenes, Interface &interface)
        : SetObject(className, true), _scenes(scenes), _interface(interface) {}

    /** In the order they came, whatever the group's own is by now. The first is a map of tiles, which shows nothing. */
    const std::vector<SceneObject *> &objects() const { return _objects; }
    /** Those that the mouse finds at a place, the one in front first. */
    std::vector<SceneObject *> objectsAt(Spot place) const;

    /** Lets time pass for all that's in it, and tells the script. */
    void advance(float seconds);
    /** That map's number. */
    uint32_t tileMap() const { return _tileMap; }
    /** In seconds. */
    float time() const { return _time; }
    void draw(const SceneView &view) const;

    void onAdd(Machine &machine) override;
    void onRemove(Machine &machine) override;

protected:
    bool leavesFirst() const override { return true; }
    void onMemberAdded(Object &object) override;
    void onMemberRemoved(Object &object) override;

private:
    /** As they're drawn: from layer 31 to 0, and within one as they came. */
    std::vector<SceneObject *> inOrder() const;

    Scenes &_scenes;
    Interface &_interface;
    std::vector<SceneObject *> _objects;
    uint32_t _tileMap = 0;
    float _time = 0;
};

/** Every scene there is: time passes in all of them, shown or not. */
class Scenes {
public:
    explicit Scenes(Interface &interface);
    Scenes(const Scenes &) = delete;
    Scenes &operator=(const Scenes &) = delete;

    void advance(uint32_t milliseconds);

    void add(const Scene &scene) { _scenes.push_back(scene.id()); }
    void remove(const Scene &scene) { std::erase(_scenes, scene.id()); }

private:
    Machine &_machine;
    std::vector<uint32_t> _scenes;
};

/** The control that a scene shows in (scene_window.cpp). */
void addSceneWindow(Interface &interface);

} // namespace reluva::tgb
