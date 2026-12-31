// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/scene/scene.h"

#include <algorithm>
#include <functional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tgb {

namespace {

/** t2dSceneWindow: the control that a scene shows in. It and the scene's objects are told of the mouse. */
class SceneWindow : public Control {
public:
    using Control::Control;

    static void describe(Fields &fields) {
        fields.add("lockMouse", &SceneWindow::_locksMouse);
        fields.add("useWindowMouseEvents", &SceneWindow::_takesMouse);
        fields.add("useObjectMouseEvents", &SceneWindow::_objectsTakeMouse);
    }

    void draw(Painter &painter, Point at) override {
        const Rect window(at.x, at.y, at.x + extent().x, at.y + extent().y);
        if (const Scene *const shown = scene()) {
            const Rect before = painter.clip();
            Rect inside = window;
            inside.clip(before);
            painter.setClip(inside);
            shown->draw({painter, interface().resources(), camera, window});
            painter.setClip(before);
        }
        drawChildren(painter, at);
    }

    void mouseDown(const MouseInput &mouse) override { tell("onMouseDown", mouse); }
    void mouseUp(const MouseInput &mouse) override {
        tell("onMouseUp", mouse);
        // It's told where the mouse is once more after that.
        mouseMoved(mouse);
    }
    void mouseMoved(const MouseInput &mouse) override { move("onMouseMove", mouse); }
    void mouseDragged(const MouseInput &mouse) override { move("onMouseDragged", mouse); }
    void mouseEntered() override { tellWindow("onMouseEnter", lastMouse()); }
    // Those that the mouse was on aren't told, nor again when it comes back to them.
    void mouseLeft() override { tellWindow("onMouseLeave", lastMouse()); }

    Scene *scene() const { return dynamic_cast<Scene *>(machine().objects().find(_scene)); }
    void setScene(const Scene *scene) { _scene = scene ? scene->id() : 0; }
    void setObjectsTakeMouse(bool take) { _objectsTakeMouse = take; }
    void setTakesMouse(bool take) { _takesMouse = take; }

    /** Where the mouse is in the scene, on the window or not. */
    Spot mouseSpot() const { return spotAt(lastMouse().at); }

    Camera camera;

private:
    MouseInput lastMouse() const { return interface().canvas() ? interface().canvas()->lastMouse() : MouseInput(); }
    Spot spotAt(Point screen) const {
        const Point corner = onCanvas();
        return camera.toRoom(Rect(corner.x, corner.y, corner.x + extent().x, corner.y + extent().y), screen);
    }
    // Which keys are held isn't told: 0, for none.
    Arguments argumentsFor(const MouseInput &mouse) const {
        return {"0", spotText(spotAt(mouse.at), 6), integerText(mouse.clicks)};
    }

    void tellWindow(const char *what, const MouseInput &mouse) {
        if (_takesMouse)
            machine().callMethod(*this, what, argumentsFor(mouse));
    }
    // By their numbers, as each may take away the next.
    void tellObjects(const char *what, const MouseInput &mouse, const std::vector<uint32_t> &objects) {
        for (const uint32_t id : objects)
            if (Object *const object = machine().objects().find(id))
                machine().callMethod(*object, what, argumentsFor(mouse));
    }
    std::vector<uint32_t> objectsUnder(const MouseInput &mouse) const {
        std::vector<uint32_t> ids;
        if (const Scene *const shown = _objectsTakeMouse ? scene() : nullptr)
            for (const SceneObject *const object : shown->objectsAt(spotAt(mouse.at)))
                ids.push_back(object->id());
        return ids;
    }

    void tell(const char *what, const MouseInput &mouse) {
        tellWindow(what, mouse);
        tellObjects(what, mouse, objectsUnder(mouse));
    }
    void move(const char *what, const MouseInput &mouse) {
        tellWindow(what, mouse);
        if (!_objectsTakeMouse)
            return;
        const std::vector<uint32_t> now = objectsUnder(mouse);
        const std::vector<uint32_t> before = std::exchange(_under, now);
        const auto without = [](std::vector<uint32_t> some, const std::vector<uint32_t> &others) {
            std::erase_if(some,
                          [&](uint32_t id) { return std::find(others.begin(), others.end(), id) != others.end(); });
            return some;
        };
        tellObjects("onMouseLeave", mouse, without(before, now));
        tellObjects("onMouseEnter", mouse, without(now, before));
        tellObjects(what, mouse, now);
    }

    uint32_t _scene = 0;
    bool _locksMouse = false;
    bool _takesMouse = true;
    bool _objectsTakeMouse = false;
    std::vector<uint32_t> _under; // the objects that the mouse is on
};

} // namespace

void addSceneWindow(Interface &interface) {
    interface.addClass<SceneWindow>("t2dSceneWindow", "GuiControl");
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
        return scene ? Answer(int32_t(scene->id())) : "";
    });
    add("resetSceneGraph", 0, 0, [](SceneWindow &window, const Arguments &) -> Answer {
        window.setScene(nullptr);
        return {};
    });
    add("getCurrentCameraPosition", 0, 0,
        [](SceneWindow &window, const Arguments &) -> Answer { return spotText(window.camera.middle, 6); });
    add("getCurrentCameraArea", 0, 0, [](SceneWindow &window, const Arguments &) -> Answer {
        const Spot size = window.camera.size;
        const Spot corner{window.camera.middle.x - size.x / 2, window.camera.middle.y - size.y / 2};
        // Its last is a unit short of the far side, as a rectangle of pixels has it.
        return spotText(corner, 6) + " " + spotText({corner.x + size.x - 1, corner.y + size.y - 1}, 6);
    });
    // The middle, and perhaps the size: four numbers, however they're shared out.
    add("setCurrentCameraPosition", 1, 4, [](SceneWindow &window, const Arguments &a) -> Answer {
        std::string all;
        for (const std::string &argument : a)
            all += argument + " ";
        std::istringstream words(all);
        for (float *const part :
             {&window.camera.middle.x, &window.camera.middle.y, &window.camera.size.x, &window.camera.size.y})
            if (std::string word; words >> word)
                *part = textNumber(word);
        return {};
    });
    add("getMousePosition", 0, 0,
        [](SceneWindow &window, const Arguments &) -> Answer { return spotText(window.mouseSpot(), 6); });
    add("setUseObjectMouseEvents", 1, 1, [](SceneWindow &window, const Arguments &a) -> Answer {
        window.setObjectsTakeMouse(textTruth(a[0]));
        return {};
    });
    add("setUseWindowMouseEvents", 1, 1, [](SceneWindow &window, const Arguments &a) -> Answer {
        window.setTakesMouse(textTruth(a[0]));
        return {};
    });
}

} // namespace reluva::tgb
