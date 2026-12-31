// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/control.h"

#include "engines/tgb/interface/interface.h"

#include <algorithm>
#include <cstddef>

namespace reluva::tgb {

namespace {

enum Across { kRight, kWidth, kLeft, kCenter, kRelative };

constexpr size_t kNine = 9;

// A place and a size along one side, after the parent's went from one to another.
struct Span {
    int at;
    int length;
};

Span resized(Span span, int way, int before, int after) {
    switch (way) {
    case kWidth:
        return {span.at, span.length + after - before};
    case kLeft:
        return {span.at + after - before, span.length};
    case kCenter:
        return {(after - span.length) >> 1, span.length};
    case kRelative: {
        if (!before)
            return span;
        const int end = int(int64_t(span.at + span.length) * after / before);
        const int start = int(int64_t(span.at) * after / before);
        return {start, end - start};
    }
    default:
        return span;
    }
}

// Parts of a theme from the first given: the corners at their own size, and
// the sides made to fit between. The middle, if there's one, is counted, but
// drawn only if it's asked for.
void drawAround(Painter &painter, const Profile &profile, const Rect &area, size_t first, bool hasMiddle,
                bool drawsMiddle) {
    const std::shared_ptr<const image::Image> picture = profile.theme();
    const size_t count = hasMiddle ? kNine : kNine - 1;
    if (!picture || profile.themeParts().size() < first + count)
        return;
    const Rect *const parts = &profile.themeParts()[first];
    const Rect &lastCorner = parts[count - 3];
    const int columns[] = {area.left, area.left + parts[0].width(), area.right - parts[2].width(), area.right};
    const int rows[] = {area.top, area.top + parts[0].height(), area.bottom - lastCorner.height(), area.bottom};
    size_t part = 0;
    for (size_t row = 0; row < 3; row++)
        for (size_t column = 0; column < 3; column++) {
            const bool isMiddle = row == 1 && column == 1;
            if (isMiddle && !hasMiddle)
                continue;
            const Rect to(columns[column], rows[row], columns[column + 1], rows[row + 1]);
            if (!to.isEmpty() && (!isMiddle || drawsMiddle))
                painter.picture(*picture, parts[part], to);
            part++;
        }
}

} // namespace

Control::Control(Name className, const Fields &fields, Interface &interface)
    : FieldObject(className, fields, true), _interface(interface) {
}

void Control::describe(Fields &fields) {
    fields.add("canSave", &Control::_canSave);
    fields.add("canSaveDynamicFields", &Control::_canSaveOwnFields);
    fields.add("class", &Control::_class);
    fields.add("superclass", &Control::_superClass);
    fields.add("Profile", {[](const Object &object, std::string_view) {
                               const auto &control = static_cast<const Control &>(object);
                               const Profile *const profile = control._profile ? control.profile() : nullptr;
                               return profile && profile->name() ? *profile->name() : std::string();
                           },
                           [](Object &object, std::string_view, const std::string &value) {
                               auto &control = static_cast<Control &>(object);
                               const Objects &objects = control.machine().objects();
                               const Object *found = dynamic_cast<const Profile *>(objects.find(value));
                               if (!found)
                                   found = objects.find("GuiDefaultProfile");
                               control._profile = found ? found->id() : 0;
                           }});
    fields.add("HorizSizing", &Control::_across, {"right", "width", "left", "center", "relative"});
    fields.add("VertSizing", &Control::_down, {"bottom", "height", "top", "center", "relative"});
    fields.add("position", &Control::_position);
    fields.add("Extent", &Control::_extent);
    fields.add("MinExtent", &Control::_leastExtent);
    fields.add("Visible", &Control::_isVisible);
    fields.add("Variable", &Control::_variable);
    fields.add("Command", &Control::_command);
    fields.add("AltCommand", &Control::_altCommand);
    fields.add("Accelerator", &Control::_accelerator);
    fields.add("tooltipprofile", &Control::_tooltipProfile);
    fields.add("tooltip", &Control::_tooltip);
    fields.add("hovertime", &Control::_hoverTime);
    fields.add("langTableMod", &Control::_languageTable);
}

void Control::setField(Machine &machine, Name name, std::string_view index, const std::string &value) {
    FieldObject::setField(machine, name, index, value);
    // One hidden by its field, and not by `setVisible`, still can't keep the keys.
    if (!_isVisible)
        _interface.forget(*this);
}

void Control::onAdd(Machine &machine) {
    linkNames(machine, _class, _superClass);
    machine.callMethod(*this, "onAdd", {});
}

void Control::onRemove(Machine &machine) {
    machine.callMethod(*this, "onRemove", {});
    _interface.forget(*this);
    unlinkNames(machine, _class, _superClass);
}

const Profile *Control::profile() const {
    const Objects &objects = machine().objects();
    const Object *const own = _profile ? objects.find(_profile) : objects.find("GuiDefaultProfile");
    return dynamic_cast<const Profile *>(own);
}

Control *Control::parent() const {
    return dynamic_cast<Control *>(group());
}

Control *Control::child(size_t index) const {
    return index < members().size() ? dynamic_cast<Control *>(members()[index]) : nullptr;
}

void Control::resize(Point position, Point extent) {
    const Point before = _extent;
    _position = position;
    _extent = {std::max(extent.x, _leastExtent.x), std::max(extent.y, _leastExtent.y)};
    if (!(before == _extent))
        for (size_t n = 0; n < members().size(); n++)
            if (Control *const inside = child(n))
                inside->resizeWithParent(before, _extent);
    if (Control *const outer = parent())
        outer->childResized(*this);
}

void Control::resizeWithParent(Point before, Point after) {
    const Span across = resized({_position.x, _extent.x}, _across, before.x, after.x);
    const Span down = resized({_position.y, _extent.y}, _down, before.y, after.y);
    resize({across.at, down.at}, {across.length, down.length});
}

Point Control::onCanvas() const {
    Point at = _position;
    for (const Control *outer = parent(); outer; outer = outer->parent()) {
        at.x += outer->_position.x;
        at.y += outer->_position.y;
    }
    return at;
}

void Control::setVisible(bool isVisible) {
    _isVisible = isVisible;
    if (!isVisible)
        _interface.forget(*this);
}

void Control::setActive(bool isActive) {
    _isActive = isActive;
    if (!isActive)
        _interface.forget(*this);
}

void Control::wake() {
    if (_isAwake)
        return;
    _isAwake = true;
    // The scripts that are told may change what's in it.
    const std::vector<Object *> inside = members();
    for (Object *const object : inside)
        if (auto *const control = has(*object) ? dynamic_cast<Control *>(object) : nullptr)
            control->wake();
    onWake();
    machine().callMethod(*this, "onWake", {});
}

void Control::sleep() {
    if (!_isAwake)
        return;
    const std::vector<Object *> inside = members();
    for (Object *const object : inside)
        if (auto *const control = has(*object) ? dynamic_cast<Control *>(object) : nullptr)
            control->sleep();
    onSleep();
    _interface.forget(*this);
    machine().callMethod(*this, "onSleep", {});
    _isAwake = false;
}

void Control::onMemberAdded(Object &object) {
    if (auto *const control = dynamic_cast<Control *>(&object)) {
        if (_isAwake)
            control->wake();
        childResized(*control);
    }
}

void Control::onMemberRemoved(Object &object) {
    if (auto *const control = dynamic_cast<Control *>(&object))
        control->sleep();
}

void Control::draw(Painter &painter, Point at) {
    drawBack(painter, Rect(at.x, at.y, at.x + _extent.x, at.y + _extent.y));
    drawChildren(painter, at);
}

void Control::drawBack(Painter &painter, const Rect &area) const {
    const Profile *const looks = profile();
    if (!looks)
        return;
    if (looks->isOpaque)
        painter.fill(area, looks->fill);
    drawBorder(painter, *looks, area);
}

void Control::drawChildren(Painter &painter, Point at) {
    const Rect outer = painter.clip();
    for (size_t n = 0; n < members().size(); n++) {
        Control *const inside = child(n);
        if (!inside || !inside->_isVisible)
            continue;
        const Point place(at.x + inside->_position.x, at.y + inside->_position.y);
        Rect area(place.x, place.y, place.x + inside->_extent.x, place.y + inside->_extent.y);
        area.clip(outer);
        if (area.isEmpty())
            continue;
        painter.setClip(area);
        inside->draw(painter, place);
    }
    painter.setClip(outer);
}

void Control::drawText(Painter &painter, const Rect &area, const std::string &text, Colour colour) const {
    const Profile *const looks = profile();
    const Font *const font = looks ? looks->font() : nullptr;
    if (!font)
        return;
    const int width = textWidth(*font, text);
    int x = area.left;
    if (looks->justify == Profile::kRight)
        x = area.right - width;
    else if (looks->justify == Profile::kCenter)
        x += (area.width() - width) / 2;
    const int y = area.top + (area.height() - font->lineHeight) / 2;
    painter.text(*font, x, y, text, colour, &looks->fontColours);
}

Control *Control::controlAt(Point point) {
    // The last drawn is on top.
    for (size_t n = members().size(); n-- > 0;) {
        Control *const inside = child(n);
        if (!inside || !inside->_isVisible)
            continue;
        const Point within(point.x - inside->_position.x, point.y - inside->_position.y);
        if (within.x < 0 || within.y < 0 || within.x >= inside->_extent.x || within.y >= inside->_extent.y)
            continue;
        Control *const found = inside->controlAt(within);
        const Profile *const looks = found ? found->profile() : nullptr;
        if (looks && looks->isModal)
            return found;
    }
    return this;
}

bool Control::mouseWheel(const MouseInput &mouse, int steps) {
    Control *const outer = parent();
    return outer && outer->mouseWheel(mouse, steps);
}

bool Control::keyDown(const KeyInput &key) {
    Control *const outer = parent();
    return outer && outer->keyDown(key);
}

bool Control::takesKeys() const {
    const Profile *const looks = profile();
    return looks && looks->takesKeys && _isVisible && _isActive && _isAwake;
}

std::string Control::value() const {
    return _variable.empty() ? "" : machine().variable(_variable);
}

void Control::setValue(const std::string &value) {
    tellVariable(value);
}

void Control::run(const std::string &command) {
    if (command.empty())
        return;
    machine().setVariable("$ThisControl", integerText(id()));
    machine().evaluate(command);
}

void Control::tellVariable(const std::string &value) {
    if (!_variable.empty())
        machine().setVariable(_variable[0] == '$' ? _variable : "$" + _variable, value);
}

void drawNineParts(Painter &painter, const Profile &profile, const Rect &area, size_t set) {
    if (profile.themeParts().size() >= (set + 1) * kNine)
        drawAround(painter, profile, area, set * kNine, true, true);
}

void drawBorder(Painter &painter, const Profile &profile, const Rect &area) {
    constexpr int kThemed = -1;
    constexpr int kThemedAround = -2;
    constexpr int kFilled = 5;
    if (profile.border == kThemed) {
        drawAround(painter, profile, area, 0, true, false);
    } else if (profile.border == kThemedAround) {
        drawAround(painter, profile, area, 0, false, false);
    } else if (profile.border == 1 || profile.border == kFilled) {
        if (profile.border == kFilled)
            painter.fill(area, profile.fill);
        painter.frame(area, profile.borderColour);
    }
}

} // namespace reluva::tgb
