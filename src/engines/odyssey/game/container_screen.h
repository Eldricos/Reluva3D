// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A container's screen, container.gui, and the items it lists
// (docs/engines/odyssey/games/kotor/systems/items.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}
class GUIPainter;

/**
 * An item's icon: "i", baseitems.2da's itemclass and the variation in
 * three digits, the variation the item's TextureVar when the row's
 * modeltype isn't 0 and its ModelVariation when it is, by 0x5553d0 and
 * 0x5b2bc0; with genderspecific set, "_m" before the digits.
 */
std::string itemIcon(std::string_view itemClass, int modelType, bool genderSpecific, int modelVariation,
                     int textureVariation);

/** A row of the container's list. */
struct ContainerItem {
    std::string name;
    std::string icon; ///< Its picture's name
};

/** What became of the screen after an event. */
enum class ContainerResult { kOpen, kTake, kClosed };

/** A container's items, 640 x 480, centred in the window. */
class ContainerScreen {
public:
    /** Reads its layout; `title` shows over the list. */
    Error open(const kotor::Resources &resources, GUIPainter &painter, std::string title,
               std::vector<ContainerItem> items, int width, int height);

    /** Takes a pointer's or key's event: Get Items takes, Close or Escape closes. */
    ContainerResult event(const Event &ev);

    /** Draws it into `overlay`. */
    void draw(Surface &overlay) const;

    /** How many rows fit in the list at once. */
    int rowsShown() const;

    const std::vector<ContainerItem> &items() const { return _items; }
    const std::string &title() const { return _title; }

private:
    GUIExtent box() const;
    GUIExtent row(int index) const;
    std::string buttonAt(int x, int y) const;

    GUIPainter *_painter = nullptr;
    GUILayout _layout;
    std::string _title;
    std::vector<ContainerItem> _items;
    int _selected = -1;
    int _width = 0;
    int _height = 0;
    std::string _hovered;
    std::string _pressed;
};

} // namespace reluva::odyssey
