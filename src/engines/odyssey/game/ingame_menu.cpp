// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/ingame_menu.h"

#include "common/fs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <map>

namespace reluva::odyssey {

namespace {

bool inside(const GUIExtent &box, int x, int y) {
    return x >= box.left && x < box.left + box.width && y >= box.top && y < box.top + box.height;
}

Error readLayout(const kotor::Resources &resources, const char *name, GUILayout &layout) {
    std::vector<uint8_t> bytes;
    GFF gff;
    Error err = resources.read(name, resourceTypeOf("gui"), bytes);
    if (!err)
        err = gff.read(bytes);
    if (!err)
        err = layout.read(gff);
    if (err)
        return Error::fail(std::string(name) + ".gui: " + err.message);
    return Error::success();
}

// A picture centred on a place, at its own size (guessed).
void drawAt(Surface &overlay, const GUIPicture &p, float x, float y, float radians = 0) {
    if (!p.read || p.image.w <= 0)
        return;
    const int w = p.image.w;
    const int h = p.image.h;
    drawPictureTurned(overlay, p, int(x) - w / 2, int(y) - h / 2, w, h, {1, 1, 1}, 1.0f, radians);
}

} // namespace

Error InGameMenu::open(const kotor::Resources &resources, GUIPainter &painter, MapView map, int width, int height) {
    _painter = &painter;
    _width = width;
    _height = height;
    if (Error err = readLayout(resources, "top", _top))
        return err;
    if (Error err = readLayout(resources, "map", _mapLayout))
        return err;
    _map = std::move(map);
    _note = _map.notes.empty() ? -1 : 0;
    _hovered.clear();
    _pressed.clear();
    return Error::success();
}

// Both layouts are made for 640 x 480 from its top left, so both move as
// the party screen does (inferred: the tabs' row is the top of the map's).
std::string InGameMenu::buttonAt(const GUILayout &layout, int x, int y) const {
    const GUIExtent p = placePanel({0, 0, 640, 480}, GUIPlacement::kCentred640, _width, _height);
    std::string found;
    for (const GUIControl &c : layout.controls())
        if (GUIControlType(c.type) == GUIControlType::kButton &&
            inside({p.left + c.extent.left, p.top + c.extent.top, c.extent.width, c.extent.height}, x, y))
            found = fs::toLower(c.tag);
    return found;
}

GUIExtent InGameMenu::mapBox() const {
    const GUIExtent p = placePanel({0, 0, 640, 480}, GUIPlacement::kCentred640, _width, _height);
    const GUIControl *view = _mapLayout.find("lbl_map");
    if (!view)
        return {};
    return {p.left + view->extent.left, p.top + view->extent.top, view->extent.width, view->extent.height};
}

// Up goes to the note before, Down the one after, round (guessed); the
// other tabs, Party Selection and Return to Spaceport do nothing yet.
MenuResult InGameMenu::event(const Event &ev) {
    if (ev.type == EventType::kKeyDown && !ev.repeat && ev.key == key::kEscape)
        return MenuResult::kClosed;
    const auto at = [&] {
        const std::string tab = buttonAt(_top, ev.mouseX, ev.mouseY);
        return tab.empty() ? buttonAt(_mapLayout, ev.mouseX, ev.mouseY) : "top:" + tab;
    };
    if (ev.type == EventType::kMouseMove) {
        _hovered = at();
    } else if (ev.type == EventType::kMouseDown) {
        _pressed = at();
    } else if (ev.type == EventType::kMouseUp) {
        const std::string up = at();
        const bool same = !up.empty() && up == _pressed;
        _pressed.clear();
        const int notes = int(_map.notes.size());
        if (same && up == "btn_exit")
            return MenuResult::kClosed;
        if (same && up == "btn_up" && notes > 0)
            _note = (_note + notes - 1) % notes;
        if (same && up == "btn_down" && notes > 0)
            _note = (_note + 1) % notes;
    }
    return MenuResult::kOpen;
}

// The map's left 440 by 256 pixels in LBL_Map, one to one, as the
// minimap shows them; each note a whitetarget, the one shown ringed by
// lbl_mapcircle; the leader mm_barrow, turned the way they face (guessed:
// the names are the map's, 0x690970, but its drawing isn't traced).
void InGameMenu::draw(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    state["lbl_area"].text = _map.areaName.empty() ? " " : _map.areaName;
    state["lbl_mapnote"].text = _note >= 0 ? _map.notes[size_t(_note)].text : " ";
    state["lbl_map"].hidden = true;
    if (!_hovered.empty() && _hovered.rfind("top:", 0) != 0)
        state[_hovered].highlighted = true;
    _painter->draw(overlay, _mapLayout, GUIPlacement::kCentred640, state);

    const GUIExtent box = mapBox();
    const GUIPicture &map = _painter->pictures().get(_map.picture);
    if (map.read && map.image.w > 0 && map.image.h > 0 && box.width > 0) {
        const float u = std::min(1.0f, float(box.width) / float(map.image.w));
        const float v = std::min(1.0f, float(box.height) / float(map.image.h));
        drawPicture(overlay, map, 0, 0, u, v, box.left, box.top, int(u * float(map.image.w)),
                    int(v * float(map.image.h)), {1, 1, 1}, 1.0f);
    }
    const GUIPicture &target = _painter->pictures().get("whitetarget");
    for (size_t i = 0; i < _map.notes.size(); ++i) {
        const std::array<float, 2> &p = _map.notes[i].at;
        drawAt(overlay, target, float(box.left) + p[0], float(box.top) + p[1]);
        if (int(i) == _note)
            drawAt(overlay, _painter->pictures().get("lbl_mapcircle"), float(box.left) + p[0], float(box.top) + p[1]);
    }
    if (_map.leader)
        drawAt(overlay, _painter->pictures().get("mm_barrow"), float(box.left) + (*_map.leader)[0],
               float(box.top) + (*_map.leader)[1], _map.facing);

    // The tabs' row, the map's tab lit as the one open, and a tab under the
    // pointer lit too (guessed).
    std::map<std::string, GUIControlState> tabs;
    tabs["lblh_map"].highlighted = true;
    if (_hovered.rfind("top:btn_", 0) == 0)
        tabs["lblh_" + _hovered.substr(8, 3)].highlighted = true;
    _painter->draw(overlay, _top, GUIPlacement::kCentred640, tabs);
}

} // namespace reluva::odyssey
