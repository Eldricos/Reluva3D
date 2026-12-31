// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/canvas.h"

#include "common/events.h"
#include "engines/tgb/interface/interface.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace reluva::tgb {

bool isWithin(const Control *control, const Control &outer) {
    while (control && control != &outer)
        control = control->parent();
    return control != nullptr;
}

namespace {

// The controls that Tab goes through, in order.
void collectTabs(Control &control, std::vector<Control *> &found) {
    if (!control.isVisible())
        return;
    const Profile *const looks = control.profile();
    if (looks && looks->tab && control.takesKeys())
        found.push_back(&control);
    for (size_t n = 0; n < control.members().size(); n++)
        if (Control *const inside = control.child(n))
            collectTabs(*inside, found);
}

} // namespace

Control *firstTabStop(Control &control) {
    std::vector<Control *> tabs;
    collectTabs(control, tabs);
    return tabs.empty() ? nullptr : tabs.front();
}

Control *Canvas::find(uint32_t id) const {
    return id ? dynamic_cast<Control *>(machine().objects().find(id)) : nullptr;
}

const PointerObject *Canvas::pointer() const {
    return _pointer ? dynamic_cast<const PointerObject *>(machine().objects().find(_pointer)) : nullptr;
}

void Canvas::setContent(Control &control) {
    const std::vector<Object *> before = members();
    for (Object *const object : before)
        if (auto *const shown = has(*object) ? dynamic_cast<Control *>(object) : nullptr)
            putAway(*shown);
    machine().objects().put(control, *this);
    control.resize({0, 0}, extent());
    updateOver();
}

void Canvas::pushDialog(Control &control, int layer) {
    control.layer = layer;
    const uint32_t before = _focus;
    // One that's put here is in front already, and may have shown another
    // over itself as it woke.
    if (has(control))
        pushToBack(control);
    else
        machine().objects().put(control, *this);
    // Behind the first of a higher layer.
    for (size_t n = 0; n < members().size(); n++)
        if (Control *const shown = child(n); shown && shown != &control && shown->layer > layer) {
            moveBefore(control, *shown);
            break;
        }
    _captured = 0;
    // Its first control that Tab stops at gets the keys, if there's one and
    // no script has given them to another.
    if (Control *const first = firstTabStop(control); first && _focus == before && !isWithin(focus(), control))
        setFocus(first);
    machine().callMethod(control, "onDialogPush", {});
    updateOver();
}

void Canvas::popDialog(Control &control) {
    if (!has(control))
        return;
    machine().callMethod(control, "onDialogPop", {});
    if (has(control))
        putAway(control);
    // The keys go back to what had them last in what's now in front.
    const Control *const top = members().empty() ? nullptr : child(members().size() - 1);
    if (Control *const last = top && !focus() ? find(top->lastFocus) : nullptr; last && isWithin(last, *top))
        setFocus(last);
    updateOver();
}

void Canvas::popLayer(int layer) {
    const std::vector<Object *> before = members();
    for (Object *const object : before)
        if (auto *const shown = has(*object) ? dynamic_cast<Control *>(object) : nullptr;
            shown && shown->layer == layer)
            popDialog(*shown);
}

void Canvas::putAway(Control &control) {
    machine().objects().put(control, machine().objects().root());
}

void Canvas::draw(Painter &painter, Point at) {
    // What nothing covers stays from the frame before.
    drawChildren(painter, at);
}

Control *Canvas::controlUnder(Point point) {
    // The topmost dialog has the mouse all over the screen, if its profile says so.
    for (size_t n = members().size(); n-- > 0;) {
        Control *const shown = child(n);
        if (!shown || !shown->isVisible())
            continue;
        Control *const found = shown->controlAt({point.x - shown->position().x, point.y - shown->position().y});
        const Profile *const looks = found ? found->profile() : nullptr;
        const Profile *const whole = shown->profile();
        if (looks && looks->isModal)
            return found;
        if (whole && whole->isModal)
            return shown;
    }
    return nullptr;
}

void Canvas::updateOver() {
    if (_captured)
        return;
    Control *const now = controlUnder(_mouse.at);
    Control *const before = find(_over);
    if (now == before)
        return;
    if (before)
        before->mouseLeft();
    _over = now ? now->id() : 0;
    if (now)
        now->mouseEntered();
}

void Canvas::onMouseMoved(const MouseInput &mouse) {
    _mouse = mouse;
    if (Control *const captured = find(_captured)) {
        // The control that has the mouse is still told whether it's on it.
        const bool isOn = controlUnder(mouse.at) == captured;
        if (isOn != (_over == _captured)) {
            _over = isOn ? _captured : 0;
            if (isOn)
                captured->mouseEntered();
            else
                captured->mouseLeft();
        }
        captured->mouseDragged(mouse);
        return;
    }
    updateOver();
    if (Control *const over = find(_over)) {
        if (_isPressed)
            over->mouseDragged(mouse);
        else
            over->mouseMoved(mouse);
    }
}

void Canvas::onMouseDown(const MouseInput &mouse) {
    _mouse = mouse;
    _isPressed = true;
    updateOver();
    if (Control *const to = find(_captured ? _captured : _over))
        to->mouseDown(mouse);
}

void Canvas::onMouseUp(const MouseInput &mouse) {
    _mouse = mouse;
    _isPressed = false;
    if (Control *const to = find(_captured ? _captured : _over))
        to->mouseUp(mouse);
    updateOver();
}

void Canvas::onMouseWheel(const MouseInput &mouse, int steps) {
    _mouse = mouse;
    updateOver();
    if (Control *const over = find(_over))
        over->mouseWheel(mouse, steps);
}

bool Canvas::onKey(const KeyInput &key) {
    if (Control *const to = focus(); to && to->keyDown(key))
        return true;
    if (key.key == key::kTab)
        return moveFocus((key.modifiers & keymod::kShift) != 0);
    return accelerate(key);
}

void Canvas::onLeft() {
    if (Control *const captured = find(_captured))
        captured->mouseLeft();
    _captured = 0;
}

void Canvas::setFocus(Control *control) {
    if (control && !control->takesKeys())
        return;
    const uint32_t next = control ? control->id() : 0;
    if (next == _focus)
        return;
    Control *const before = focus();
    _focus = next;
    for (size_t n = 0; control && n < members().size(); n++)
        if (Control *const shown = child(n); shown && isWithin(control, *shown))
            shown->lastFocus = next;
    // Told only that another has them, and not when it goes itself.
    if (before && control)
        before->lostKeys();
    if (Control *const now = focus())
        now->gotKeys();
}

bool Canvas::moveFocus(bool isBack) {
    Control *const top = members().empty() ? nullptr : child(members().size() - 1);
    std::vector<Control *> tabs;
    if (top)
        collectTabs(*top, tabs);
    if (tabs.empty())
        return false;
    const auto at = std::find(tabs.begin(), tabs.end(), focus());
    size_t next = 0;
    if (at != tabs.end())
        next = (size_t(at - tabs.begin()) + (isBack ? tabs.size() - 1 : 1)) % tabs.size();
    else if (isBack)
        next = tabs.size() - 1;
    setFocus(tabs[next]);
    return true;
}

bool Canvas::accelerate(const KeyInput &key) {
    if (!key.key || members().empty())
        return false;
    // Of the topmost dialog's controls, by going through them all.
    std::vector<Control *> left = {child(members().size() - 1)};
    while (!left.empty()) {
        Control *const control = left.back();
        left.pop_back();
        if (!control || !control->isVisible())
            continue;
        if (!control->accelerator().empty()) {
            const std::optional<KeyChord> wanted = parseKeys(control->accelerator());
            if (wanted && wanted->matches(key.key, key.modifiers)) {
                control->accelerated();
                return true;
            }
        }
        for (size_t n = control->members().size(); n-- > 0;)
            left.push_back(control->child(n));
    }
    return false;
}

void Canvas::forget(const Control &control) {
    if (isWithin(find(_captured), control))
        _captured = 0;
    // One that's hidden is told that the mouse left it, once the mouse moves.
    if (control.isVisible() && isWithin(find(_over), control))
        _over = 0;
    if (isWithin(focus(), control))
        setFocus(nullptr);
}

namespace {

// A control that a script names; the program says so if there's none.
Control *named(Interface &interface, const std::string &function, const std::string &name) {
    auto *const control = dynamic_cast<Control *>(interface.machine().objects().find(name));
    if (!control)
        interface.machine().log(Machine::Tone::kPlain, function + "(): Invalid control: " + name);
    return control;
}

} // namespace

void addCanvas(Interface &interface) {
    interface.addClass<Canvas>("GuiCanvas", "GuiControl");
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(Canvas &, const Arguments &)> &run) {
        interface.addMethod<Canvas>("GuiCanvas", name, least, most, run);
    };
    add("setContent", 1, 1, [&interface](Canvas &canvas, const Arguments &a) -> Answer {
        if (Control *const control = named(interface, "setContent", a[0]))
            canvas.setContent(*control);
        return {};
    });
    add("getContent", 0, 0, [](Canvas &canvas, const Arguments &) -> Answer {
        return canvas.content() ? int32_t(canvas.content()->id()) : -1;
    });
    add("pushDialog", 1, 2, [&interface](Canvas &canvas, const Arguments &a) -> Answer {
        if (Control *const control = named(interface, "pushDialog", a[0]))
            canvas.pushDialog(*control, a.size() > 1 ? textInteger(a[1]) : 0);
        return {};
    });
    add("popDialog", 0, 1, [&interface](Canvas &canvas, const Arguments &a) -> Answer {
        if (Control *const control = named(interface, "popDialog", a.empty() ? "" : a[0]))
            canvas.popDialog(*control);
        return {};
    });
    add("popLayer", 0, 1, [](Canvas &canvas, const Arguments &a) -> Answer {
        canvas.popLayer(a.empty() ? 0 : textInteger(a[0]));
        return {};
    });
    add("setCursor", 1, 1, [&interface](Canvas &canvas, const Arguments &a) -> Answer {
        if (const auto *const pointer = dynamic_cast<const PointerObject *>(interface.machine().objects().find(a[0])))
            canvas.setPointer(*pointer);
        else
            interface.machine().log(Machine::Tone::kError, a[0] + " is not a valid cursor.");
        return {};
    });
    for (const bool isShown : {false, true})
        for (const char *const name : isShown ? std::vector<const char *>{"showCursor", "cursorOn"}
                                              : std::vector<const char *>{"hideCursor", "cursorOff"})
            add(name, 0, 0, [isShown](Canvas &canvas, const Arguments &) -> Answer {
                canvas.showPointer(isShown);
                return {};
            });
    add("isCursorOn", 0, 0, [](Canvas &canvas, const Arguments &) -> Answer { return canvas.isPointerShown(); });
    add("getCursorPos", 0, 0, [](Canvas &canvas, const Arguments &) -> Answer { return pointText(canvas.mouse()); });
    add("setCursorPos", 1, 2, [](Canvas &canvas, const Arguments &a) -> Answer {
        canvas.setMouse(a.size() > 1 ? Point(textInteger(a[0]), textInteger(a[1])) : textPoint(a[0], canvas.mouse()));
        return {};
    });
    for (const char *const name : {"repaint", "reset"})
        add(name, 0, 0, [](Canvas &, const Arguments &) -> Answer { return {}; });
}

} // namespace reluva::tgb
