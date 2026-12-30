// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/container_screen.h"

#include "common/fs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <cstdio>
#include <map>

namespace reluva::odyssey {

namespace {

bool inside(const GUIExtent &box, int x, int y) {
    return x >= box.left && x < box.left + box.width && y >= box.top && y < box.top + box.height;
}

} // namespace

std::string itemIcon(std::string_view itemClass, int modelType, bool genderSpecific, int modelVariation,
                     int textureVariation) {
    char digits[8];
    std::snprintf(digits, sizeof digits, "%03d", (modelType != 0 ? textureVariation : modelVariation) % 1000);
    return "i" + fs::toLower(itemClass) + (genderSpecific ? "_m_" : "_") + digits;
}

Error ContainerScreen::open(const kotor::Resources &resources, GUIPainter &painter, std::string title,
                            std::vector<ContainerItem> items, int width, int height) {
    _painter = &painter;
    _width = width;
    _height = height;
    std::vector<uint8_t> bytes;
    GFF gff;
    Error err = resources.read("container", resourceTypeOf("gui"), bytes);
    if (!err)
        err = gff.read(bytes);
    if (!err)
        err = _layout.read(gff);
    if (err)
        return Error::fail("container.gui: " + err.message);
    _title = std::move(title);
    _items = std::move(items);
    _selected = _items.empty() ? -1 : 0;
    _hovered.clear();
    _pressed.clear();
    return Error::success();
}

// Its panel's place in 640 x 480 is the middle of it (inferred), so it's
// moved as the party screen is.
GUIExtent ContainerScreen::box() const {
    return placePanel(_layout.panel().extent, GUIPlacement::kCentred640, _width, _height);
}

int ContainerScreen::rowsShown() const {
    const GUIControl *list = _layout.find("lb_items");
    return list ? itemRowsShown(*list) : 0;
}

std::string ContainerScreen::buttonAt(int x, int y) const {
    const GUIExtent p = box();
    std::string found;
    for (const GUIControl &c : _layout.controls())
        if (GUIControlType(c.type) == GUIControlType::kButton &&
            inside({p.left + c.extent.left, p.top + c.extent.top, c.extent.width, c.extent.height}, x, y))
            found = fs::toLower(c.tag);
    return found;
}

// Get Items takes them all, and Close shuts it (guessed: BTN_GIVEITEMS,
// "Switch To", isn't traced, and does nothing yet).
ContainerResult ContainerScreen::event(const Event &ev) {
    if (ev.type == EventType::kKeyDown && !ev.repeat && ev.key == key::kEscape)
        return ContainerResult::kClosed;
    if (ev.type == EventType::kMouseMove) {
        _hovered = buttonAt(ev.mouseX, ev.mouseY);
    } else if (ev.type == EventType::kMouseDown) {
        _pressed = buttonAt(ev.mouseX, ev.mouseY);
        if (const GUIControl *list = _layout.find("lb_items"))
            if (const int at = itemRowAt(*list, box(), int(_items.size()), ev.mouseX, ev.mouseY); at >= 0)
                _selected = at;
    } else if (ev.type == EventType::kMouseUp) {
        const std::string at = buttonAt(ev.mouseX, ev.mouseY);
        const bool same = !at.empty() && at == _pressed;
        _pressed.clear();
        if (same && at == "btn_ok")
            return ContainerResult::kTake;
        if (same && at == "btn_cancel")
            return ContainerResult::kClosed;
    }
    return ContainerResult::kOpen;
}

void ContainerScreen::draw(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    state["lbl_message"].text = _title;
    state["scrollbar"].hidden = int(_items.size()) <= rowsShown();
    if (!_hovered.empty())
        state[_hovered].highlighted = true;
    _painter->draw(overlay, _layout, GUIPlacement::kCentred640, state);
    if (const GUIControl *list = _layout.find("lb_items"))
        drawItemRows(*_painter, overlay, *list, box(), _items, _selected);
}

} // namespace reluva::odyssey
