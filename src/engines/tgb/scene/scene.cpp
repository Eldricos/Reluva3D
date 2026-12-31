// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/scene/scene.h"

#include "engines/tgb/interface/control.h"
#include "engines/tgb/interface/interface.h"

#include <memory>
#include <string>

namespace reluva::tgb {

namespace {

/** t2dSceneGraph: a room's pictures. */
class Scene : public SetObject {
public:
    explicit Scene(Name className) : SetObject(className, true) {}
};

/** t2dSceneWindow: the control that a room shows in. */
class SceneWindow : public Control {
public:
    using Control::Control;

    static void describe(Fields &fields) {
        fields.add("lockMouse", &SceneWindow::_locksMouse);
        fields.add("useWindowMouseEvents", &SceneWindow::_takesMouse);
        fields.add("useObjectMouseEvents", &SceneWindow::_objectsTakeMouse);
    }

    // As it is without a room; rooms aren't drawn yet.
    void draw(Painter &painter, Point at) override {
        painter.fill(Rect(at.x, at.y, at.x + extent().x, at.y + extent().y), {0, 0, 0, 255});
        drawChildren(painter, at);
    }

    Scene *scene() const { return dynamic_cast<Scene *>(machine().objects().find(_scene)); }
    void setScene(const Scene *scene) { _scene = scene ? scene->id() : 0; }
    void setObjectsTakeMouse(bool take) { _objectsTakeMouse = take; }

    /** The camera's middle, and how much of the room it takes in. */
    ///@{
    std::string cameraPlace = "0 0";
    std::string cameraSize = "100 75";
    ///@}

private:
    uint32_t _scene = 0;
    bool _locksMouse = false;
    bool _takesMouse = true;
    bool _objectsTakeMouse = false;
};

void addSceneMethods(Interface &interface) {
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(Scene &, const Arguments &)> &run) {
        interface.addMethod<Scene>("t2dSceneGraph", name, least, most, run);
    };
    Machine &machine = interface.machine();
    add("addToScene", 1, 1, [&machine](Scene &scene, const Arguments &a) -> Answer {
        if (Object *const object = machine.objects().find(a[0]))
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
    // The game's rooms have no map of tiles, nor anything to do once one has loaded.
    add("getGlobalTileMap", 0, 0, [](Scene &, const Arguments &) -> Answer { return 0; });
    add("performPostInit", 0, 0, [](Scene &, const Arguments &) -> Answer { return {}; });
    add("getSceneObjectCount", 0, 0,
        [](Scene &scene, const Arguments &) -> Answer { return int32_t(scene.members().size()); });
    add("getSceneObject", 1, 1, [](Scene &scene, const Arguments &a) -> Answer {
        const auto index = size_t(uint32_t(textInteger(a[0])));
        return index < scene.members().size() ? int32_t(scene.members()[index]->id()) : 0;
    });
    add("getSceneObjectList", 0, 0, [](Scene &scene, const Arguments &) -> Answer {
        std::string all;
        for (const Object *const object : scene.members())
            all += (all.empty() ? "" : " ") + integerText(object->id());
        return all;
    });
}

void addWindowMethods(Interface &interface) {
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(SceneWindow &, const Arguments &)> &run) {
        interface.addMethod<SceneWindow>("t2dSceneWindow", name, least, most, run);
    };
    Machine &machine = interface.machine();
    add("setSceneGraph", 1, 1, [&machine](SceneWindow &window, const Arguments &a) -> Answer {
        window.setScene(dynamic_cast<const Scene *>(machine.objects().find(a[0])));
        return {};
    });
    add("getSceneGraph", 0, 0, [](SceneWindow &window, const Arguments &) -> Answer {
        const Scene *const scene = window.scene();
        return scene ? int32_t(scene->id()) : 0;
    });
    add("resetSceneGraph", 0, 0, [](SceneWindow &window, const Arguments &) -> Answer {
        window.setScene(nullptr);
        return {};
    });
    add("getCurrentCameraPosition", 0, 0,
        [](SceneWindow &window, const Arguments &) -> Answer { return window.cameraPlace; });
    add("getCurrentCameraArea", 0, 0,
        [](SceneWindow &window, const Arguments &) -> Answer { return "0 0 " + window.cameraSize; });
    add("setCurrentCameraPosition", 1, 4, [](SceneWindow &window, const Arguments &a) -> Answer {
        window.cameraPlace = a[0];
        if (a.size() > 1)
            window.cameraSize = a[1];
        return {};
    });
    add("setUseObjectMouseEvents", 1, 1, [](SceneWindow &window, const Arguments &a) -> Answer {
        window.setObjectsTakeMouse(textTruth(a[0]));
        return {};
    });
}

void addObjectMethods(Machine &machine) {
    machine.addMethod("t2dSceneObject", "setVisible", 1, 1,
                      [](Machine &m, Object &object, const Arguments &a) -> Answer {
                          object.setField(m, m.names().add("visible"), {}, textTruth(a[0]) ? "1" : "0");
                          return {};
                      });
    machine.addMethod("t2dSceneObject", "getVisible", 0, 0,
                      [](Machine &m, Object &object, const Arguments &) -> Answer {
                          return textTruth(object.field(m, m.names().add("visible"), {}));
                      });
}

} // namespace

void addScene(Interface &interface) {
    Machine &machine = interface.machine();
    machine.addClass("t2dSceneGraph", "SimGroup", [](Name name) { return std::make_unique<Scene>(name); });
    machine.addClass("t2dImageMapDatablock", "SimDataBlock", [](Name name) { return std::make_unique<Object>(name); });
    // Their fields `class` and `superClass` give them functions, as a ScriptObject's do.
    machine.addClass("t2dSceneObject", "SimObject", nullptr);
    for (const char *const name : {"t2dStaticSprite", "t2dParticleEffect"})
        machine.addClass(name, "t2dSceneObject",
                         [](Name className) { return std::make_unique<ScriptObject>(className); });
    interface.addClass<SceneWindow>("t2dSceneWindow", "GuiControl");
    addObjectMethods(machine);
    addSceneMethods(interface);
    addWindowMethods(interface);
}

} // namespace reluva::tgb
