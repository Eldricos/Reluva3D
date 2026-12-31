// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/interface.h"

#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/interface/control.h"
#include "engines/tgb/interface/profile.h"
#include "engines/tgb/script/objects.h"

#include <utility>

namespace reluva::tgb {

namespace {

const char *const kCanvasName = "Canvas";

} // namespace

Interface::Interface(Machine &machine, std::optional<crypto::Key> key)
    : _machine(machine), _resources(machine.files(), std::move(key)), _actions(machine) {
    addClass<PointerObject>("GuiCursor", "SimObject");
    addClass<Profile>("GuiControlProfile", "SimObject");
    addCommonControls(*this);
    addCanvas(*this);
    addPictures(*this);
    addButtons(*this);
    addTexts(*this);
    addMarkup(*this);
    addLists(*this);
    addScrolling(*this);
}

Interface::~Interface() = default;

Canvas *Interface::canvas() const {
    return _canvas ? dynamic_cast<Canvas *>(_machine.objects().find(_canvas)) : nullptr;
}

Canvas &Interface::createCanvas() {
    if (Canvas *const there = canvas())
        return *there;
    const Name className = _machine.names().add("GuiCanvas");
    auto made = std::make_unique<Canvas>(className, *_fields.find("GuiCanvas")->second, *this);
    Canvas &canvas = *made;
    _canvas = _machine.objects().add(std::move(made), _machine.names().add(kCanvasName), &_machine.space("GuiCanvas"));
    canvas.resize({0, 0}, {kScreenWidth, kScreenHeight});
    canvas.wake();
    return canvas;
}

void Interface::playSound(Name profile) const {
    if (profile && !profile->empty() && onSound)
        onSound(*profile);
}

void Interface::forget(const Control &control) const {
    if (Canvas *const shown = canvas())
        shown->forget(control);
}

void addCommonControls(Interface &interface) {
    interface.addClass<Control>("GuiControl", "SimGroup");
    // The scripts that Torque's games share make these, and this game never shows them.
    for (const char *const name :
         {"GuiConsole", "GuiConsoleEditCtrl", "GuiPaneControl", "GuiPopUpMenuCtrl", "GuiTabBookCtrl", "GuiTabPageCtrl"})
        interface.addClass<Control>(name, "GuiControl");
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(Control &, const Arguments &)> &run) {
        interface.addMethod<Control>("GuiControl", name, least, most, run);
    };
    add("getPosition", 0, 0, [](Control &c, const Arguments &) -> Answer { return pointText(c.position()); });
    add("getGlobalPosition", 0, 0, [](Control &c, const Arguments &) -> Answer { return pointText(c.onCanvas()); });
    add("getExtent", 0, 0, [](Control &c, const Arguments &) -> Answer { return pointText(c.extent()); });
    add("setPosition", 2, 2, [](Control &c, const Arguments &a) -> Answer {
        c.resize({textInteger(a[0]), textInteger(a[1])}, c.extent());
        return {};
    });
    add("resize", 4, 4, [](Control &c, const Arguments &a) -> Answer {
        c.resize({textInteger(a[0]), textInteger(a[1])}, {textInteger(a[2]), textInteger(a[3])});
        return {};
    });
    add("setVisible", 1, 1, [](Control &c, const Arguments &a) -> Answer {
        c.setVisible(textTruth(a[0]));
        return {};
    });
    add("isVisible", 0, 0, [](Control &c, const Arguments &) -> Answer { return c.isVisible(); });
    add("setActive", 1, 1, [](Control &c, const Arguments &a) -> Answer {
        c.setActive(textTruth(a[0]));
        return {};
    });
    add("isActive", 0, 0, [](Control &c, const Arguments &) -> Answer { return c.isActive(); });
    add("isAwake", 0, 0, [](Control &c, const Arguments &) -> Answer { return c.isAwake(); });
    add("getValue", 0, 0, [](Control &c, const Arguments &) -> Answer { return c.value(); });
    add("setValue", 1, 1, [](Control &c, const Arguments &a) -> Answer {
        c.setValue(a[0]);
        return {};
    });
    add("setProfile", 1, 1, [&interface](Control &c, const Arguments &a) -> Answer {
        Machine &machine = interface.machine();
        c.setField(machine, machine.names().add("Profile"), "", a[0]);
        return {};
    });
    add("makeFirstResponder", 1, 1, [&interface](Control &c, const Arguments &a) -> Answer {
        Canvas *const canvas = interface.canvas();
        if (canvas && textTruth(a[0]))
            canvas->setFocus(&c);
        else if (canvas && canvas->focus() == &c)
            canvas->setFocus(nullptr);
        return {};
    });
}

} // namespace reluva::tgb
