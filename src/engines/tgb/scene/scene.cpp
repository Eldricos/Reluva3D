// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/scene/scene.h"

#include "engines/tgb/scene/image_map.h"
#include "engines/tgb/scene/particles.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <string>

namespace reluva::tgb {

void Scene::onAdd(Machine &machine) {
    _scenes.add(*this);
    // It counts among the scene's objects, which the game's scripts pick from by number.
    Object &map = machine.create("t2dTileMap");
    _tileMap = map.id();
    machine.objects().put(map, *this);
    machine.callMethod(*this, "onAdd", {});
}

void Scene::onRemove(Machine &machine) {
    machine.callMethod(*this, "onRemove", {});
    _scenes.remove(*this);
}

void Scene::onMemberAdded(Object &object) {
    if (auto *const added = dynamic_cast<SceneObject *>(&object)) {
        _objects.push_back(added);
        added->setScene(this);
    }
}

void Scene::onMemberRemoved(Object &object) {
    // It may be half gone already, so it's only looked for.
    const auto found =
        std::find_if(_objects.begin(), _objects.end(), [&object](const SceneObject *one) { return one == &object; });
    if (found == _objects.end())
        return;
    (*found)->setScene(nullptr);
    _objects.erase(found);
}

std::vector<SceneObject *> Scene::inOrder() const {
    std::vector<SceneObject *> all = _objects;
    std::stable_sort(all.begin(), all.end(),
                     [](const SceneObject *a, const SceneObject *b) { return a->layer() > b->layer(); });
    return all;
}

std::vector<SceneObject *> Scene::objectsAt(Spot place) const {
    std::vector<SceneObject *> found = inOrder();
    std::erase_if(found, [place](const SceneObject *object) { return !object->isUnder(place); });
    std::reverse(found.begin(), found.end());
    return found;
}

void Scene::advance(float seconds) {
    _time += seconds;
    Machine &machine = _interface.machine();
    // What an effect calls as it ends can add and remove others.
    std::vector<uint32_t> ids;
    for (const SceneObject *const object : _objects)
        ids.push_back(object->id());
    for (const uint32_t id : ids)
        if (auto *const object = dynamic_cast<SceneObject *>(machine.objects().find(id)))
            object->advance(seconds);
    machine.callMethod(*this, "onUpdateScene", {});
}

void Scene::draw(const SceneView &view) const {
    for (const SceneObject *const object : inOrder())
        if (object->isVisible())
            object->draw(view);
}

Scenes::Scenes(Interface &interface) : _machine(interface.machine()) {
    Machine &machine = _machine;
    // Words of the original program's own, before any script's. Two items
    // called Top and Level are written as these are.
    for (const char *const word : {"top", "level"})
        machine.names().add(word);
    machine.addClass("t2dImageMapDatablock", "SimDataBlock",
                     [](Name name) { return std::make_unique<ImageMap>(name); });
    machine.addClass("t2dSceneGraph", "SimGroup",
                     [this, &interface](Name name) { return std::make_unique<Scene>(name, *this, interface); });
    addSceneObjects(interface);
    addParticles(interface);
    addSceneWindow(interface);

    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(Scene &, const Arguments &)> &run) {
        interface.addMethod<Scene>("t2dSceneGraph", name, least, most, run);
    };
    add("addToScene", 1, 1, [&machine](Scene &scene, const Arguments &a) -> Answer {
        Object *const object = machine.objects().find(a[0]);
        const auto *const sprite = dynamic_cast<const SceneObject *>(object);
        if (sprite && sprite->scene())
            machine.log(Machine::Tone::kWarning, "t2dSceneGraph::addToScene() - Object '" + integerText(object->id()) +
                                                     "' is already in a SceneGraph!.");
        else if (object)
            machine.objects().put(*object, scene);
        return {};
    });
    add("removeFromScene", 1, 1, [&machine](Scene &scene, const Arguments &a) -> Answer {
        if (Object *const object = machine.objects().find(a[0]); object && scene.has(*object))
            machine.objects().takeOut(*object, scene);
        return {};
    });
    add("clearScene", 0, 1, [&machine](Scene &scene, const Arguments &a) -> Answer {
        const bool deletes = a.empty() || textTruth(a[0]);
        const std::vector<Object *> all = scene.members();
        for (Object *const object : all)
            if (scene.has(*object)) {
                if (deletes)
                    machine.objects().remove(*object);
                else
                    machine.objects().takeOut(*object, scene);
            }
        return {};
    });
    add("getGlobalTileMap", 0, 0, [](Scene &scene, const Arguments &) -> Answer { return int32_t(scene.tileMap()); });
    add("performPostInit", 0, 0, [](Scene &, const Arguments &) -> Answer { return {}; });
    add("getSceneTime", 0, 0, [](Scene &scene, const Arguments &) -> Answer { return scene.time(); });
    add("getSceneObjectCount", 0, 0,
        [](Scene &scene, const Arguments &) -> Answer { return int32_t(scene.objects().size()); });
    add("getSceneObject", 1, 1, [&machine](Scene &scene, const Arguments &a) -> Answer {
        const int32_t index = textInteger(a[0]);
        if (index >= 0 && size_t(index) < scene.objects().size())
            return int32_t(scene.objects()[size_t(index)]->id());
        machine.log(Machine::Tone::kWarning,
                    "t2dSceneGraph::getSceneObject() - Cannot retrieve specified object index (" + integerText(index) +
                        ")!");
        return 0;
    });
    const auto numbersOf = [](const std::vector<SceneObject *> &objects) {
        std::string all;
        for (const SceneObject *const object : objects)
            all += integerText(object->id()) + " ";
        return all;
    };
    add("getSceneObjectList", 0, 0,
        [numbersOf](Scene &scene, const Arguments &) -> Answer { return numbersOf(scene.objects()); });
}

void Scenes::advance(uint32_t milliseconds) {
    const std::vector<uint32_t> scenes = _scenes;
    for (const uint32_t id : scenes)
        if (auto *const scene = dynamic_cast<Scene *>(_machine.objects().find(id)))
            scene->advance(float(milliseconds) / 1000);
}

} // namespace reluva::tgb
