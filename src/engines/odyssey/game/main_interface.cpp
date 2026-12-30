// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/main_interface.h"

#include "common/fs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <algorithm>
#include <array>
#include <map>

namespace reluva::odyssey {

namespace {

// What shows only in a fight, with a target, or as a notice comes and
// goes, and stays hidden while none of those is played (guessed: each is
// shown and hidden by the program's own code, not traced); matched by the
// start of the tag.
constexpr std::array<std::string_view, 27> kHidden{
    "lbl_cmbtmodemsg", "lbl_cmbtmsgbg",  "lbl_combatbg",   "lbl_actiondesc", "lbl_arrow_margin", "lbl_name",
    "lbl_healthbg",    "pb_health",      "lbl_stealthxp",  "lbl_disable",    "lbl_debilatated",  "lbl_lvlupbg",
    "lbl_levelup",     "lbl_cmbtefct",   "lbl_journal",    "lbl_cash",       "lbl_plotxp",       "lbl_itemrcvd",
    "lbl_itemlost",    "lbl_lightshift", "lbl_darkshift",  "btn_clear",      "lbl_queue",        "btn_target",
    "lbl_target",      "btn_actionup",   "btn_actiondown",
};

// A member's controls, by the names 0x686110 binds with its number, 1 the leader.
constexpr std::array<std::string_view, 5> kMemberControls{"lbl_char", "lbl_back", "pb_vit", "pb_force", "btn_char"};

bool startsWith(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool inside(const GUIExtent &box, int x, int y) {
    return x >= box.left && x < box.left + box.width && y >= box.top && y < box.top + box.height;
}

// The member a control is drawn for, 1 to 3, or 0 if it's none's.
int memberOf(std::string_view tag) {
    for (const std::string_view name : kMemberControls)
        if (tag.size() == name.size() + 1 && startsWith(tag, name) && tag.back() >= '1' && tag.back() <= '3')
            return tag.back() - '0';
    return 0;
}

} // namespace

std::string mainInterfaceLayout(int screenW) {
    switch (screenW) {
    case 1024:
        return "mipc210x7";
    case 1280:
        return "mipc212x9";
    case 1600:
        return "mipc216x12";
    default:
        return "mipc28x6";
    }
}

Error MainInterface::open(const kotor::Resources &resources, GUIPainter &painter, int width, int height) {
    _painter = &painter;
    _width = width;
    _height = height;
    _name = mainInterfaceLayout(width);
    std::vector<uint8_t> bytes;
    GFF gff;
    Error err = resources.read(_name, resourceTypeOf("gui"), bytes);
    if (!err)
        err = gff.read(bytes);
    if (!err)
        err = _layout.read(gff);
    return err ? Error::fail(_name + ".gui: " + err.message) : Error::success();
}

bool MainInterface::shown(std::string_view tag) const {
    const std::string t = fs::toLower(tag);
    // The big map behind the minimap, 512 square, by its name alone (guessed).
    if (t == "lbl_map")
        return false;
    for (const std::string_view hidden : kHidden)
        if (startsWith(t, hidden))
            return false;
    // A member's place shows only with someone in it (guessed).
    const int member = memberOf(t);
    return member == 0 || member <= int(_party.size());
}

std::string MainInterface::buttonAt(int x, int y) const {
    std::string found;
    for (const GUIControl &c : _layout.controls()) {
        const GUIControlType type = GUIControlType(c.type);
        if ((type == GUIControlType::kButton || type == GUIControlType::kToggle) && shown(c.tag) &&
            inside(c.extent, x, y))
            found = fs::toLower(c.tag);
    }
    return found;
}

bool MainInterface::event(const Event &ev) {
    if (ev.type == EventType::kMouseMove) {
        _hovered = buttonAt(ev.mouseX, ev.mouseY);
        return !_hovered.empty();
    }
    if (ev.type == EventType::kMouseDown) {
        _pressed = buttonAt(ev.mouseX, ev.mouseY);
        return !_pressed.empty();
    }
    if (ev.type == EventType::kMouseUp) {
        const std::string at = buttonAt(ev.mouseX, ev.mouseY);
        if (!at.empty() && at == _pressed)
            _clicked = at;
        _pressed.clear();
        return !at.empty();
    }
    return false;
}

std::string MainInterface::takeClicked() {
    std::string clicked;
    clicked.swap(_clicked);
    return clicked;
}

void MainInterface::setMinimap(std::string picture, std::optional<std::array<float, 2>> at, float facing) {
    _map = std::move(picture);
    _mapAt = at;
    _facing = facing;
}

// The map's pixels about the leader's, one to one in LBL_MAPVIEW, black
// past the map's edge (guessed: the minimap's drawing isn't traced).
void MainInterface::drawMinimap(Surface &overlay) const {
    const GUIControl *view = _layout.find("lbl_mapview");
    if (!view || !_mapAt)
        return;
    const GUIPicture &map = _painter->pictures().get(_map);
    if (!map.read || map.image.w <= 0 || map.image.h <= 0)
        return;
    const GUIExtent &v = view->extent;
    for (int y = std::max(v.top, 0); y < std::min(v.top + v.height, overlay.h); ++y) {
        uint8_t *row = overlay.row(y);
        for (int x = std::max(v.left, 0); x < std::min(v.left + v.width, overlay.w); ++x) {
            uint8_t *o = row + x * 4;
            o[0] = o[1] = o[2] = 0;
            o[3] = 255;
        }
    }
    const float left = (*_mapAt)[0] - float(v.width) / 2;
    const float top = (*_mapAt)[1] - float(v.height) / 2;
    const float x0 = std::max(left, 0.0f);
    const float y0 = std::max(top, 0.0f);
    const float x1 = std::min(left + float(v.width), float(map.image.w));
    const float y1 = std::min(top + float(v.height), float(map.image.h));
    if (x1 <= x0 || y1 <= y0)
        return;
    drawPicture(overlay, map, x0 / float(map.image.w), y0 / float(map.image.h), x1 / float(map.image.w),
                y1 / float(map.image.h), v.left + int(x0 - left), v.top + int(y0 - top), int(x1 - x0), int(y1 - y0),
                {1, 1, 1}, 1.0f);
}

void MainInterface::draw(Surface &overlay) const {
    drawMinimap(overlay);
    std::map<std::string, GUIControlState> state;
    for (const GUIControl &c : _layout.controls()) {
        const std::string tag = fs::toLower(c.tag);
        GUIControlState &st = state[tag];
        st.hidden = !shown(tag);
        st.highlighted = tag == _hovered;
        const int member = memberOf(tag);
        if (member == 0 || st.hidden)
            continue;
        if (startsWith(tag, "lbl_char"))
            st.picture = _party[size_t(member - 1)].portrait;
        // Full until the rules give vitality and Force points (guessed).
        if (startsWith(tag, "pb_"))
            st.value = c.maxValue;
    }
    state["lbl_mapview"].hidden = true;
    // The leader's arrow, turned the way they face (guessed).
    state["lbl_arrow"].hidden = true;
    _painter->draw(overlay, _layout, GUIPlacement::kAsGiven, state);
    if (const GUIControl *arrow = _layout.find("lbl_arrow"); arrow && arrow->border && _mapAt) {
        const GUIExtent &e = arrow->extent;
        drawPictureTurned(overlay, _painter->pictures().get(arrow->border->fill), e.left, e.top, e.width, e.height,
                          arrow->border->color, 1.0f, _facing);
    }
}

} // namespace reluva::odyssey
