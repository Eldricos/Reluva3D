// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A list of items, each its icon and name in a row of a layout's list,
// as the container screen and the inventory show them
// (docs/engines/odyssey/games/kotor/systems/items.md).

#include "common/types.h"
#include "engines/odyssey/formats/gui.h"

#include <string>
#include <vector>

namespace reluva::odyssey {

class GUIPainter;

/** An item as a list shows it. */
struct ContainerItem {
    std::string name;
    std::string icon;        ///< Its picture's name
    std::string description; ///< Its UTI's DescIdentified, or its Description; empty for none
    std::string slots;       ///< Its base item's baseitems.2da equipableslots; empty for none
};

/** How many rows of `list`, a list control, fit in it at once; 0 with no proto item. */
int itemRowsShown(const GUIControl &list);

/** Row `index`'s box, for `list` in a panel placed at `panel`. */
GUIExtent itemRow(const GUIControl &list, const GUIExtent &panel, int index);

/** Draws as many of `items` as fit in `list`, the one at `selected` lit. */
void drawItemRows(GUIPainter &painter, Surface &overlay, const GUIControl &list, const GUIExtent &panel,
                  const std::vector<ContainerItem> &items, int selected);

/** The row of `list` at (x, y), of `count`, or -1. */
int itemRowAt(const GUIControl &list, const GUIExtent &panel, int count, int x, int y);

} // namespace reluva::odyssey
