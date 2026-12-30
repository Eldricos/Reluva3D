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

// The proto item's box, one under the other from its own place by its
// height and the list's padding (guessed: the list's drawing isn't traced).
GUIExtent ContainerScreen::row(int index) const {
    const GUIControl *list = _layout.find("lb_items");
    if (!list || list->protoItem.empty())
        return {};
    const GUIExtent &e = list->protoItem[0].extent;
    const GUIExtent p = box();
    return {p.left + e.left, p.top + e.top + index * (e.height + list->padding), e.width, e.height};
}

int ContainerScreen::rowsShown() const {
    const GUIControl *list = _layout.find("lb_items");
    if (!list || list->protoItem.empty())
        return 0;
    const GUIExtent &e = list->protoItem[0].extent;
    const int room = list->extent.top + list->extent.height - e.top;
    return e.height + list->padding > 0 ? std::max(0, (room + list->padding) / (e.height + list->padding)) : 0;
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
        const int shown = std::min(rowsShown(), int(_items.size()));
        for (int i = 0; i < shown; ++i)
            if (inside(row(i), ev.mouseX, ev.mouseY))
                _selected = i;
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

// Each row its icon in a square at its left and its name beside it, in
// the proto item's font and colour, the one selected drawn with its
// highlight (guessed).
void ContainerScreen::draw(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    state["lbl_message"].text = _title;
    const int shown = std::min(rowsShown(), int(_items.size()));
    state["scrollbar"].hidden = int(_items.size()) <= rowsShown();
    if (!_hovered.empty())
        state[_hovered].highlighted = true;
    _painter->draw(overlay, _layout, GUIPlacement::kCentred640, state);
    const GUIControl *list = _layout.find("lb_items");
    if (!list || list->protoItem.empty())
        return;
    GUIControl proto = list->protoItem[0];
    for (int i = 0; i < shown; ++i) {
        const GUIExtent r = row(i);
        GUIControlState s;
        s.highlighted = i == _selected;
        proto.text.reset();
        _painter->drawControl(overlay, proto, r.left - proto.extent.left, r.top - proto.extent.top, s);
        const GUIPicture &icon = _painter->pictures().get(_items[size_t(i)].icon);
        drawPicture(overlay, icon, 0, 0, 1, 1, r.left, r.top, r.height, r.height, {1, 1, 1}, 1.0f);
        if (const std::optional<GUIText> &t = list->protoItem[0].text) {
            const std::array<float, 3> color = t->color ? *t->color : std::array<float, 3>{1, 1, 1};
            const GUIExtent words{r.left + r.height + 4, r.top, r.width - r.height - 4, r.height};
            _painter->drawText(overlay, t->font, _items[size_t(i)].name, words, t->alignment, color, 1.0f, true);
        }
    }
}

} // namespace reluva::odyssey
