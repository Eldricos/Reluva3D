// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/item_list.h"

#include "engines/odyssey/gui/painter.h"

#include <algorithm>
#include <optional>

namespace reluva::odyssey {

int itemRowsShown(const GUIControl &list) {
    if (list.protoItem.empty())
        return 0;
    const GUIExtent &e = list.protoItem[0].extent;
    const int room = list.extent.top + list.extent.height - e.top;
    return e.height + list.padding > 0 ? std::max(0, (room + list.padding) / (e.height + list.padding)) : 0;
}

// The proto item's box, one under the other from its own place by its
// height and the list's padding (guessed: the list's drawing isn't traced).
GUIExtent itemRow(const GUIControl &list, const GUIExtent &panel, int index) {
    if (list.protoItem.empty())
        return {};
    const GUIExtent &e = list.protoItem[0].extent;
    return {panel.left + e.left, panel.top + e.top + index * (e.height + list.padding), e.width, e.height};
}

int itemRowAt(const GUIControl &list, const GUIExtent &panel, int count, int x, int y) {
    const int shown = std::min(itemRowsShown(list), count);
    for (int i = 0; i < shown; ++i) {
        const GUIExtent r = itemRow(list, panel, i);
        if (x >= r.left && x < r.left + r.width && y >= r.top && y < r.top + r.height)
            return i;
    }
    return -1;
}

// Each row its icon in a square at its left and its name beside it, in
// the proto item's font and colour, the one selected drawn with its
// highlight (guessed).
void drawItemRows(GUIPainter &painter, Surface &overlay, const GUIControl &list, const GUIExtent &panel,
                  const std::vector<ContainerItem> &items, int selected) {
    if (list.protoItem.empty())
        return;
    GUIControl proto = list.protoItem[0];
    proto.text.reset();
    const int shown = std::min(itemRowsShown(list), int(items.size()));
    for (int i = 0; i < shown; ++i) {
        const GUIExtent r = itemRow(list, panel, i);
        GUIControlState s;
        s.highlighted = i == selected;
        painter.drawControl(overlay, proto, r.left - proto.extent.left, r.top - proto.extent.top, s);
        const GUIPicture &icon = painter.pictures().get(items[size_t(i)].icon);
        drawPicture(overlay, icon, 0, 0, 1, 1, r.left, r.top, r.height, r.height, {1, 1, 1}, 1.0f);
        if (const std::optional<GUIText> &t = list.protoItem[0].text) {
            const std::array<float, 3> color = t->color ? *t->color : std::array<float, 3>{1, 1, 1};
            const GUIExtent words{r.left + r.height + 4, r.top, r.width - r.height - 4, r.height};
            painter.drawText(overlay, t->font, items[size_t(i)].name, words, t->alignment, color, 1.0f, true);
        }
    }
}

} // namespace reluva::odyssey
