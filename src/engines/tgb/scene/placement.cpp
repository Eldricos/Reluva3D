// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/scene/placement.h"

#include "common/maths.h"

namespace reluva::tgb {

namespace {

constexpr float kPi = 3.14159265358979f;

} // namespace

Spot Placement::toRoom(Spot own) const {
    const float radians = degrees * kPi / 180;
    const float across = own.x * size.x / 2 * (flipX ? -1.0f : 1.0f);
    const float down = own.y * size.y / 2 * (flipY ? -1.0f : 1.0f);
    const float cos = maths::cos(radians);
    const float sin = maths::sin(radians);
    return {middle.x + across * cos - down * sin, middle.y + across * sin + down * cos};
}

Spot Camera::toScreen(const Rect &window, Spot room) const {
    return {float(window.left) + (room.x - middle.x + size.x / 2) * float(window.width()) / size.x,
            float(window.top) + (room.y - middle.y + size.y / 2) * float(window.height()) / size.y};
}

Spot Camera::toRoom(const Rect &window, Point screen) const {
    // The share is rounded to 32 bits and the sum isn't, as the scripts can see from its last digits.
    const auto part = [](int from, float share, float corner) { return float(from * double(share) + double(corner)); };
    return {part(screen.x - window.left, size.x / float(window.width()), middle.x - size.x / 2),
            part(screen.y - window.top, size.y / float(window.height()), middle.y - size.y / 2)};
}

Quad Camera::toScreen(const Rect &window, const Placement &placement) const {
    const Spot corner = toScreen(window, placement.toRoom({-1, -1}));
    const Spot right = toScreen(window, placement.toRoom({1, -1}));
    const Spot below = toScreen(window, placement.toRoom({-1, 1}));
    return {corner.x, corner.y, right.x - corner.x, right.y - corner.y, below.x - corner.x, below.y - corner.y};
}

} // namespace reluva::tgb
