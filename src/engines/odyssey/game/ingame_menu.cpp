// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/ingame_menu.h"

#include "common/fs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/game/equipment.h"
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

Error InGameMenu::open(const kotor::Resources &resources, GUIPainter &painter, MapView map, InventoryView inventory,
                       EquipmentView equipment, MenuPage page, int width, int height) {
    _painter = &painter;
    _width = width;
    _height = height;
    if (Error err = readLayout(resources, "top", _top))
        return err;
    if (Error err = readLayout(resources, "map", _mapLayout))
        return err;
    if (Error err = readLayout(resources, "inventory", _inventoryLayout))
        return err;
    if (Error err = readLayout(resources, "equip", _equipmentLayout))
        return err;
    // Without its layout the messages' tab shows an empty screen, as the
    // other menus are kept to.
    if (readLayout(resources, "messages", _messagesLayout))
        _messagesLayout = GUILayout();
    // The dialog first, as BTN_SHOW's own words, 42142 Show Feedback, say
    // (inferred).
    _showingFeedback = false;
    _page = page;
    _map = std::move(map);
    _note = _map.notes.empty() ? -1 : 0;
    _inventory = std::move(inventory);
    _selected = _inventory.items.empty() ? -1 : 0;
    _equipment = std::move(equipment);
    _slot = -1;
    _fitSelected = -1;
    _hovered.clear();
    _pressed.clear();
    return Error::success();
}

// Both layouts are made for 640 x 480 from its top left, so both move as
// the party screen does (inferred: the tabs' row is the top of the map's).
std::string InGameMenu::buttonAt(const GUILayout &layout, int x, int y) const {
    const GUIExtent p = panel();
    std::string found;
    for (const GUIControl &c : layout.controls())
        if (GUIControlType(c.type) == GUIControlType::kButton &&
            inside({p.left + c.extent.left, p.top + c.extent.top, c.extent.width, c.extent.height}, x, y))
            found = fs::toLower(c.tag);
    return found;
}

const GUILayout &InGameMenu::pageLayout() const {
    if (_page == MenuPage::kMessages)
        return _messagesLayout;
    if (_page == MenuPage::kEquipment)
        return _equipmentLayout;
    return _page == MenuPage::kInventory ? _inventoryLayout : _mapLayout;
}

GUIExtent InGameMenu::panel() const {
    return placePanel({0, 0, 640, 480}, GUIPlacement::kCentred640, _width, _height);
}

std::vector<size_t> InGameMenu::fitting() const {
    std::vector<size_t> found;
    for (size_t i = 0; i < _equipment.items.size(); ++i)
        if (fitsSlot(_equipment.items[i].slots, _slot))
            found.push_back(i);
    return found;
}

std::optional<std::pair<int, size_t>> InGameMenu::equipping() const {
    const std::vector<size_t> fits = fitting();
    if (_slot < 0 || _fitSelected < 0 || size_t(_fitSelected) >= fits.size())
        return std::nullopt;
    return std::pair<int, size_t>{_slot, fits[size_t(_fitSelected)]};
}

void InGameMenu::setEquipment(EquipmentView equipment) {
    _equipment = std::move(equipment);
    _fitSelected = fitting().empty() ? -1 : 0;
}

GUIExtent InGameMenu::mapBox() const {
    const GUIExtent p = panel();
    const GUIControl *view = _mapLayout.find("lbl_map");
    if (!view)
        return {};
    return {p.left + view->extent.left, p.top + view->extent.top, view->extent.width, view->extent.height};
}

// Up goes to the note before, Down the one after, round (guessed); the
// other tabs, Party Selection, Return to Spaceport and the inventory's
// Use Item, Quest Items and party buttons do nothing yet.
MenuResult InGameMenu::event(const Event &ev) {
    if (ev.type == EventType::kKeyDown && !ev.repeat && ev.key == key::kEscape)
        return MenuResult::kClosed;
    const auto at = [&] {
        const std::string tab = buttonAt(_top, ev.mouseX, ev.mouseY);
        return tab.empty() ? buttonAt(pageLayout(), ev.mouseX, ev.mouseY) : "top:" + tab;
    };
    if (ev.type == EventType::kMouseMove) {
        _hovered = at();
    } else if (ev.type == EventType::kMouseDown) {
        _pressed = at();
        const GUIControl *list = _inventoryLayout.find("lb_items");
        if (_page == MenuPage::kInventory && list)
            if (const int row = itemRowAt(*list, panel(), int(_inventory.items.size()), ev.mouseX, ev.mouseY); row >= 0)
                _selected = row;
        const GUIControl *fits = _equipmentLayout.find("lb_items");
        if (_page == MenuPage::kEquipment && fits)
            if (const int row = itemRowAt(*fits, panel(), int(fitting().size()), ev.mouseX, ev.mouseY); row >= 0)
                _fitSelected = row;
    } else if (ev.type == EventType::kMouseUp) {
        const std::string up = at();
        const bool same = !up.empty() && up == _pressed;
        _pressed.clear();
        const int notes = int(_map.notes.size());
        if (same && up == "btn_exit")
            return MenuResult::kClosed;
        if (same && up == "top:btn_map")
            _page = MenuPage::kMap;
        if (same && up == "top:btn_inv")
            _page = MenuPage::kInventory;
        if (same && up == "top:btn_equ")
            _page = MenuPage::kEquipment;
        if (same && up == "top:btn_msg")
            _page = MenuPage::kMessages;
        if (same && _page == MenuPage::kMessages && up == "btn_show")
            _showingFeedback = !_showingFeedback;
        if (same && _page == MenuPage::kEquipment && up.rfind("btn_inv_", 0) == 0)
            if (const EquipmentSlot *s = equipmentSlot(up.substr(4))) {
                _slot = s->slot;
                _fitSelected = fitting().empty() ? -1 : 0;
            }
        if (same && _page == MenuPage::kEquipment && up == "btn_equip" && equipping())
            return MenuResult::kEquip;
        if (same && _page == MenuPage::kEquipment && up == "btn_back")
            return MenuResult::kClosed;
        if (same && _page == MenuPage::kMap && up == "btn_up" && notes > 0)
            _note = (_note + notes - 1) % notes;
        if (same && _page == MenuPage::kMap && up == "btn_down" && notes > 0)
            _note = (_note + 1) % notes;
    }
    return MenuResult::kOpen;
}

// The map's left 440 by 256 pixels in LBL_Map, one to one, as the
// minimap shows them; each note a whitetarget, the one shown ringed by
// lbl_mapcircle; the leader mm_barrow, turned the way they face (guessed:
// the names are the map's, 0x690970, but its drawing isn't traced).
void InGameMenu::drawMap(Surface &overlay) const {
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
}

// The party's items in LB_Items, the selected one's description in
// LB_DESCRIPTION, and the leader's portrait in LBL_PORT (guessed: the
// names are bound at 0x6ae6e5 to 0x6ae9b3, but their filling isn't
// traced). The credits, vitality and defence aren't kept yet, so their
// labels are left empty.
void InGameMenu::drawInventory(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    state["lbl_credits_value"].text = " ";
    state["lbl_vit"].text = " ";
    state["lbl_def"].text = " ";
    if (!_inventory.portrait.empty())
        state["lbl_port"].picture = _inventory.portrait;
    if (!_hovered.empty() && _hovered.rfind("top:", 0) != 0)
        state[_hovered].highlighted = true;
    const GUIControl *list = _inventoryLayout.find("lb_items");
    if (list)
        state["scrollbar"].hidden = int(_inventory.items.size()) <= itemRowsShown(*list);
    _painter->draw(overlay, _inventoryLayout, GUIPlacement::kCentred640, state);
    const GUIExtent p = panel();
    if (list)
        drawItemRows(*_painter, overlay, *list, p, _inventory.items, _selected);
    const GUIControl *about = _inventoryLayout.find("lb_description");
    if (about && _selected >= 0 && !about->protoItem.empty() && about->protoItem[0].text) {
        const GUIText &t = *about->protoItem[0].text;
        const std::array<float, 3> color = t.color ? *t.color : std::array<float, 3>{1, 1, 1};
        const GUIExtent &e = about->protoItem[0].extent;
        const GUIExtent words{p.left + e.left, p.top + e.top, e.width,
                              about->extent.top + about->extent.height - e.top};
        _painter->drawText(overlay, t.font, _inventory.items[size_t(_selected)].description, words, t.alignment, color,
                           1.0f, true);
    }
}

// Each slot's label its item's icon, or the empty slot's picture; the
// slot chosen lit, and its name over the list of the party's items that
// go in it (guessed: the screen's filling isn't traced). LB_DESC lies over
// the slots, so isn't drawn until when it shows is known.
void InGameMenu::drawEquipment(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    state["lbl_cantequip"].hidden = true;
    state["lb_desc"].hidden = true;
    for (const EquipmentSlot &s : equipmentSlots()) {
        const std::string tag = fs::toLower(s.controls);
        const auto worn = _equipment.worn.find(s.slot);
        state["lbl_" + tag].picture = worn != _equipment.worn.end() ? worn->second.icon : "i" + std::string(s.picture);
        if (s.slot == _slot)
            state["btn_" + tag].selected = state["btn_" + tag].highlighted = true;
    }
    const auto name = _equipment.names.find(_slot);
    state["lbl_slotname"].text = name != _equipment.names.end() ? name->second : " ";
    if (!_equipment.portrait.empty())
        state["lbl_portrait"].picture = _equipment.portrait;
    if (!_hovered.empty() && _hovered.rfind("top:", 0) != 0)
        state[_hovered].highlighted = true;
    std::vector<ContainerItem> rows;
    for (const size_t i : fitting())
        rows.push_back(_equipment.items[i]);
    const GUIControl *list = _equipmentLayout.find("lb_items");
    if (list)
        state["scrollbar"].hidden = int(rows.size()) <= itemRowsShown(*list);
    _painter->draw(overlay, _equipmentLayout, GUIPlacement::kCentred640, state);
    const GUIExtent p = panel();
    if (list)
        drawItemRows(*_painter, overlay, *list, p, rows, _fitSelected);
}

// The list shown takes what fits of the newest, each wrapped to the proto
// item's width in its font, one under another from the list's top; the
// other list hidden (guessed: the screen's filling isn't traced).
void InGameMenu::drawMessages(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    state[_showingFeedback ? "lb_dialog" : "lb_messages"].hidden = true;
    state["scrollbar"].hidden = true;
    const std::string &words = _showingFeedback ? _messages.showDialog : _messages.showFeedback;
    if (!words.empty())
        state["btn_show"].text = words;
    if (!_hovered.empty() && _hovered.rfind("top:", 0) != 0)
        state[_hovered].highlighted = true;
    _painter->draw(overlay, _messagesLayout, GUIPlacement::kCentred640, state);
    const GUIControl *list = _messagesLayout.find(_showingFeedback ? "lb_messages" : "lb_dialog");
    if (!list || list->protoItem.empty() || !list->protoItem[0].text)
        return;
    const GUIControl &proto = list->protoItem[0];
    const GUIText &t = *proto.text;
    const std::array<float, 3> color = t.color ? *t.color : std::array<float, 3>{1, 1, 1};
    const GUIExtent p = panel();
    const int line = std::max(1, _painter->lineHeight(t.font));
    const int bottom = list->extent.top + list->extent.height;
    const std::vector<std::string> &lines = _showingFeedback ? _messages.feedback : _messages.dialog;
    // From the newest back, as many as fit, then drawn oldest first.
    std::vector<std::pair<const std::string *, int>> shown;
    int height = 0;
    for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
        const int h = line * std::max(1, _painter->lineCount(t.font, *it, proto.extent.width));
        if (proto.extent.top + height + h > bottom)
            break;
        height += h;
        shown.emplace_back(&*it, h);
    }
    int top = proto.extent.top;
    for (auto it = shown.rbegin(); it != shown.rend(); ++it) {
        _painter->drawText(overlay, t.font, *it->first,
                           {p.left + proto.extent.left, p.top + top, proto.extent.width, it->second}, t.alignment,
                           color, 1.0f, true);
        top += it->second;
    }
}

void InGameMenu::draw(Surface &overlay) const {
    if (_page == MenuPage::kMessages)
        drawMessages(overlay);
    else if (_page == MenuPage::kEquipment)
        drawEquipment(overlay);
    else if (_page == MenuPage::kInventory)
        drawInventory(overlay);
    else
        drawMap(overlay);
    // The tabs' row, the open one's tab lit, and a tab under the pointer
    // lit too (guessed).
    std::map<std::string, GUIControlState> tabs;
    tabs[_page == MenuPage::kMessages    ? "lblh_msg"
         : _page == MenuPage::kEquipment ? "lblh_equ"
         : _page == MenuPage::kInventory ? "lblh_inv"
                                         : "lblh_map"]
        .highlighted = true;
    if (_hovered.rfind("top:btn_", 0) == 0)
        tabs["lblh_" + _hovered.substr(8, 3)].highlighted = true;
    _painter->draw(overlay, _top, GUIPlacement::kCentred640, tabs);
}

} // namespace reluva::odyssey
