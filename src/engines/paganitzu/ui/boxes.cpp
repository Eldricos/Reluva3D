// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/boxes.h"

namespace reluva::paganitzu {

void openBox(Painter &painter, Console &console, Rect area, Painter::Edges edges) {
    constexpr int kGrowth = 10;
    constexpr int kPauseMs = 4; // as fast as the PC manages, in the original
    const int x = area.left + (area.width() - 1) / 2;
    const int y = area.top + (area.height() - 1) / 2;
    Rect grown(x, y, x + 1, y + 1);
    while (grown.left > area.left + kGrowth || grown.top > area.top + kGrowth) {
        if (grown.left > area.left + kGrowth) {
            grown.left -= kGrowth;
            grown.right += kGrowth;
        }
        if (grown.top > area.top + kGrowth) {
            grown.top -= kGrowth;
            grown.bottom += kGrowth;
        }
        painter.box(grown, edges);
        console.pause(kPauseMs);
    }
    painter.box(area, edges);
    console.pause(kPauseMs);
}

} // namespace reluva::paganitzu
