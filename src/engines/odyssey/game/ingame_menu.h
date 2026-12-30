// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The menus opened from the main interface's buttons: top.gui's row of
// tabs over the tab's own screen, of which the map's, map.gui, the
// inventory's, inventory.gui, the equipment's, equip.gui, and the
// messages', messages.gui, are drawn
// (docs/engines/odyssey/games/kotor/systems/menus.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/game/item_list.h"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}
class GUIPainter;

/** A note on the area's map: a waypoint's MapNote, at its place in the map's pixels. */
struct MapNote {
    std::string text;
    std::array<float, 2> at{};
};

/** What the map shows: the area's, the leader on it, and its notes. */
struct MapView {
    std::string picture; ///< lbl_map and the area's name
    std::string areaName;
    std::optional<std::array<float, 2>> leader; ///< In the map's pixels; none off the map
    float facing = 0;                           ///< The leader's, turned as the map is, in radians
    std::vector<MapNote> notes;
};

/** What the inventory shows: the party's items, and the leader's portrait. */
struct InventoryView {
    std::vector<ContainerItem> items;
    std::string portrait; ///< The picture's name; empty for none
};

/** What the equipment shows: the player's items worn, and the party's they could wear. */
struct EquipmentView {
    std::map<int, ContainerItem> worn; ///< By the scripts' INVENTORY_SLOT_ number
    std::vector<ContainerItem> items;  ///< The party's, as the inventory lists them
    std::map<int, std::string> names;  ///< Each slot's name, by its number
    std::string portrait;              ///< The picture's name; empty for none
};

/** What the messages show: the feedback given, and what's been said; oldest first. */
struct MessagesView {
    std::vector<std::string> feedback;
    std::vector<std::string> dialog;
    std::string showFeedback; ///< BTN_SHOW's words while the dialog's shown
    std::string showDialog;   ///< And while the feedback is
};

/** What became of the menus after an event: kEquip asks for equipping() to be put on. */
enum class MenuResult { kOpen, kClosed, kEquip };

/** The menus' screens drawn so far, by their tab. */
enum class MenuPage { kMap, kInventory, kEquipment, kMessages };

/** The in-game menus, 640 x 480, centred in the window. */
class InGameMenu {
public:
    /** Reads top.gui, map.gui, inventory.gui and equip.gui, and opens at `page`. */
    Error open(const kotor::Resources &resources, GUIPainter &painter, MapView map, InventoryView inventory,
               EquipmentView equipment, MenuPage page, int width, int height);
    /**
     * Takes a pointer's or key's event: Close or Escape closes; the map's
     * and the inventory's tabs show theirs; on the map, Up and Down go
     * through the notes, and in the inventory a click on a row selects it;
     * in the equipment a slot's button chooses it, a row selects one of the
     * items that go in it, and Equip asks for it to be put on.
     */
    MenuResult event(const Event &ev);
    void draw(Surface &overlay) const;
    MenuPage page() const { return _page; }
    /** The note shown under the map, by its index in the view's; -1 with none. */
    int note() const { return _note; }
    const MapView &map() const { return _map; }
    /** The item selected in the inventory, by its index in the view's; -1 with none. */
    int selected() const { return _selected; }
    const InventoryView &inventory() const { return _inventory; }
    const EquipmentView &equipment() const { return _equipment; }
    /** The equipment's slot chosen, its INVENTORY_SLOT_ number; -1 with none. */
    int slot() const { return _slot; }
    /** The indices in the equipment's items of those that go in the chosen slot. */
    std::vector<size_t> fitting() const;
    /** The item asked for by kEquip: the slot, and its index in the equipment's items; none with no row selected. */
    std::optional<std::pair<int, size_t>> equipping() const;
    /** Shows what's worn and had anew, after an item was put on, the slot kept chosen. */
    void setEquipment(EquipmentView equipment);
    /** What the messages' screen shows; none until given. */
    void setMessages(MessagesView messages) { _messages = std::move(messages); }
    const MessagesView &messages() const { return _messages; }
    /** Whether the messages' screen shows the feedback, else what's been said. */
    bool showingFeedback() const { return _showingFeedback; }

private:
    std::string buttonAt(const GUILayout &layout, int x, int y) const;
    const GUILayout &pageLayout() const;
    GUIExtent mapBox() const;
    void drawMap(Surface &overlay) const;
    void drawInventory(Surface &overlay) const;
    void drawEquipment(Surface &overlay) const;
    void drawMessages(Surface &overlay) const;
    GUIExtent panel() const;

    GUIPainter *_painter = nullptr;
    GUILayout _top;
    GUILayout _mapLayout;
    GUILayout _inventoryLayout;
    GUILayout _equipmentLayout;
    GUILayout _messagesLayout;
    MenuPage _page = MenuPage::kMap;
    MapView _map;
    int _note = -1;
    InventoryView _inventory;
    int _selected = -1;
    EquipmentView _equipment;
    int _slot = -1;
    int _fitSelected = -1; // of fitting()
    MessagesView _messages;
    bool _showingFeedback = false;
    int _width = 0;
    int _height = 0;
    std::string _hovered;
    std::string _pressed;
};

} // namespace reluva::odyssey
