// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/movement.h"

#include <algorithm>

namespace reluva::keen::vorticons {

// First down or up, then to the side, each against the first wall of the
// tiles that it comes to (0x2c97, and 0xa616 for the map).
unsigned moveToWall(Object &o, const WallTest &wall) {
    Box &box = o.box;
    unsigned sides = 0;
    // The edge that leads, whether it has come to another tile, and how far
    // it's into that.
    const auto newTile = [](int32_t edge, int moved) { return tileOf(edge) != tileOf(edge - moved); };

    const int left = tileOf(box.left);
    const int right = tileOf(box.right);
    box.top += o.moveY;
    box.bottom += o.moveY;
    const auto moveBackY = [&](int by, Side side) {
        o.speedY = 0;
        o.moveY = int16_t(o.moveY + by);
        box.top += by;
        box.bottom += by;
        sides |= side;
    };
    if (o.moveY > 0 && newTile(box.bottom, o.moveY)) {
        for (int x = left; x <= right && !sides; ++x)
            if (wall(x, tileOf(box.bottom), kBottomSide))
                moveBackY(-((box.bottom + 1) % kTile), kBottomSide);
    } else if (o.moveY < 0 && newTile(box.top, o.moveY)) {
        for (int x = left; x <= right && !sides; ++x)
            if (wall(x, tileOf(box.top), kTopSide))
                moveBackY(kTile - box.top % kTile, kTopSide);
    }

    box.left += o.moveX;
    box.right += o.moveX;
    const int top = tileOf(box.top);
    const int bottom = tileOf(box.bottom);
    const auto moveBackX = [&](int by, Side side) {
        o.speedX = 0;
        o.moveX = int16_t(o.moveX + by);
        box.left += by;
        box.right += by;
        sides |= side;
    };
    if (o.moveX > 0 && newTile(box.right, o.moveX)) {
        for (int y = top; y <= bottom && !(sides & kRightSide); ++y)
            if (wall(tileOf(box.right), y, kRightSide))
                moveBackX(-((box.right + 1) % kTile), kRightSide);
    } else if (o.moveX < 0 && newTile(box.left, o.moveX)) {
        for (int y = top; y <= bottom && !(sides & kLeftSide); ++y)
            if (wall(tileOf(box.left), y, kLeftSide))
                moveBackX(kTile - box.left % kTile, kLeftSide);
    }
    return sides;
}

// Also half a tile under the last row that a whole view has (0x066b).
void View::setLevel(const Level &level) {
    constexpr int kColumns = 22;
    constexpr int kRows = 15;
    right = (level.width - kColumns) * kTile;
    bottom = (level.height - kRows) * kTile + kTile / 2;
}

void View::follow(const Object &keen) {
    constexpr int32_t kRight = 11 * kTile;
    constexpr int32_t kLeft = 9 * kTile;
    constexpr int32_t kDown = 7 * kTile;
    constexpr int32_t kUp = 3 * kTile;
    const int32_t across = keen.x - x;
    const int32_t down = keen.y - y;
    if (keen.moveX > 0 && across > kRight)
        x = std::min(x + keen.moveX, right);
    else if (keen.moveX < 0 && across < kLeft)
        x = std::max(x + keen.moveX, kEdge);
    if (keen.moveY > 0 && down > kDown)
        y = std::min(y + keen.moveY, bottom);
    else if (keen.moveY < 0 && down < kUp)
        y = std::max(y + keen.moveY, kEdge);
}

} // namespace reluva::keen::vorticons
