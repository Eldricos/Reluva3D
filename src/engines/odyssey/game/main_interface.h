// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The main interface drawn over an area: the party's portraits, the menus'
// buttons, the actions and the minimap
// (docs/engines/odyssey/games/kotor/systems/interface.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}
class GUIPainter;

/**
 * The main interface's layout for a window `screenW` wide: those made for
 * 1024, 1280 and 1600, and `mipc28x6` for any other width, by 0x688cef.
 */
std::string mainInterfaceLayout(int screenW);

/** A party member as the interface shows them. */
struct InterfaceMember {
    std::string portrait; ///< portraits.2da's baseresref; empty for none
};

/** The main interface, its layout as given in the window. */
class MainInterface {
public:
    /** Reads the layout for the window's width. */
    Error open(const kotor::Resources &resources, GUIPainter &painter, int width, int height);

    /** The party, the leader first: up to three shown. */
    void setParty(std::vector<InterfaceMember> party) { _party = std::move(party); }

    /**
     * The minimap: the area's map picture, the leader's place on it in
     * its pixels (none if off it, or if the area has no map), and the
     * way they face, in radians clockwise from the map's up.
     */
    void setMinimap(std::string picture, std::optional<std::array<float, 2>> at, float facing);

    /** Takes a pointer's event; true if it fell on one of its buttons. */
    bool event(const Event &ev);
    /** The button last pressed and let go on, by its lower-case tag, since this was called; empty if none. */
    std::string takeClicked();

    /** Draws it into `overlay`. */
    void draw(Surface &overlay) const;

    /** Whether the control tagged `tag` (in any case) is drawn. */
    bool shown(std::string_view tag) const;

    /** The layout's name. */
    const std::string &layoutName() const { return _name; }

private:
    std::string buttonAt(int x, int y) const;
    void drawMinimap(Surface &overlay) const;

    GUIPainter *_painter = nullptr;
    GUILayout _layout;
    std::string _name;
    std::vector<InterfaceMember> _party;
    std::string _hovered;
    std::string _map;
    std::string _pressed;
    std::string _clicked;
    std::optional<std::array<float, 2>> _mapAt;
    float _facing = 0;
    int _width = 0;
    int _height = 0;
};

} // namespace reluva::odyssey
