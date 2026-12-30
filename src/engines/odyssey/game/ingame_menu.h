// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The menus opened from the main interface's buttons: top.gui's row of
// tabs over the tab's own screen, of which the map's, map.gui, and the
// inventory's, inventory.gui, are drawn
// (docs/engines/odyssey/games/kotor/systems/menus.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/game/item_list.h"

#include <array>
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

/** What became of the menus after an event. */
enum class MenuResult { kOpen, kClosed };

/** The menus' screens drawn so far, by their tab. */
enum class MenuPage { kMap, kInventory };

/** The in-game menus, 640 x 480, centred in the window. */
class InGameMenu {
public:
    /** Reads top.gui, map.gui and inventory.gui, and opens at `page`. */
    Error open(const kotor::Resources &resources, GUIPainter &painter, MapView map, InventoryView inventory,
               MenuPage page, int width, int height);
    /**
     * Takes a pointer's or key's event: Close or Escape closes; the map's
     * and the inventory's tabs show theirs; on the map, Up and Down go
     * through the notes, and in the inventory a click on a row selects it.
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

private:
    std::string buttonAt(const GUILayout &layout, int x, int y) const;
    const GUILayout &pageLayout() const;
    GUIExtent mapBox() const;
    void drawMap(Surface &overlay) const;
    void drawInventory(Surface &overlay) const;

    GUIPainter *_painter = nullptr;
    GUILayout _top;
    GUILayout _mapLayout;
    GUILayout _inventoryLayout;
    MenuPage _page = MenuPage::kMap;
    MapView _map;
    int _note = -1;
    InventoryView _inventory;
    int _selected = -1;
    int _width = 0;
    int _height = 0;
    std::string _hovered;
    std::string _pressed;
};

} // namespace reluva::odyssey
