// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/polygons.h"

#include <algorithm>
#include <cstddef>

namespace reluva::jedi {

namespace {

constexpr Fixed kNearest = kOne;
constexpr Fixed kFullLight = fromWhole(31);

Fixed size(Fixed value) {
    return value < 0 ? Fixed(-uint32_t(value)) : value;
}

PolygonCorner between(const PolygonCorner &a, const PolygonCorner &b, Fixed part) {
    PolygonCorner out;
    for (size_t i = 0; i < out.at.size(); ++i)
        out.at[i] = add(a.at[i], multiply(subtract(b.at[i], a.at[i]), part));
    return out;
}

// Goes round the corners, keeping those within, and putting one where an
// edge goes out or comes in.
template<typename Limit, typename Meet>
std::vector<PolygonCorner> cut(const std::vector<PolygonCorner> &corners, size_t axis, bool isLeast, Limit limitOf,
                               Meet meet) {
    std::vector<PolygonCorner> out;
    for (size_t i = 0; i < corners.size(); ++i) {
        const PolygonCorner &from = corners[i == 0 ? corners.size() - 1 : i - 1];
        const PolygonCorner &to = corners[i];
        const auto past = [&](const PolygonCorner &c) {
            const int64_t over = int64_t(c.at[axis]) - limitOf(c);
            return isLeast ? over : -over;
        };
        const int64_t first = past(from);
        const int64_t second = past(to);
        if (first < 0 && second < 0)
            continue;
        if (first >= 0)
            out.push_back(from);
        if (first != 0 && second != 0 && (first < 0) != (second < 0))
            out.push_back(meet(from, to));
    }
    return out;
}

// Cuts at the plane through the camera on which `axis` is slope * z.
template<typename Slope>
std::vector<PolygonCorner> cutSide(const std::vector<PolygonCorner> &corners, size_t axis, bool isLeast, Slope slope) {
    constexpr size_t kZ = PolygonCorner::kZ;
    return cut(
        corners, axis, isLeast, [&](const PolygonCorner &c) { return slope(c.at[kZ]); },
        [&](const PolygonCorner &from, const PolygonCorner &to) {
            const Fixed da = subtract(to.at[axis], from.at[axis]);
            const Fixed dz = subtract(to.at[kZ], from.at[kZ]);
            const Fixed product = subtract(multiply(from.at[axis], to.at[kZ]), multiply(to.at[axis], from.at[kZ]));
            const Fixed divisor = subtract(slope(dz), da);
            const Fixed z = divisor != 0 ? divide(product, divisor) : product;
            const Fixed a = slope(z);
            const Fixed part =
                size(dz) > size(da) ? divide(subtract(z, from.at[kZ]), dz) : divide(subtract(a, from.at[axis]), da);
            PolygonCorner met = between(from, to, part);
            met.at[axis] = a;
            met.at[kZ] = z;
            return met;
        });
}

} // namespace

std::vector<PolygonCorner> cutToView(const View &view, std::vector<PolygonCorner> corners) {
    constexpr size_t kZ = PolygonCorner::kZ;
    corners = cut(
        corners, kZ, true, [](const PolygonCorner &) { return kNearest; },
        [](const PolygonCorner &from, const PolygonCorner &to) {
            PolygonCorner met =
                between(from, to, divide(subtract(kNearest, from.at[kZ]), subtract(to.at[kZ], from.at[kZ])));
            met.at[kZ] = kNearest;
            return met;
        });
    const auto left = [](Fixed z) { return Fixed(-uint32_t(z)); };
    const auto right = [](Fixed z) { return z; };
    const auto top = [&](Fixed z) { return multiply(view.topSlope(), z); };
    const auto bottom = [&](Fixed z) { return multiply(view.bottomSlope(), z); };
    if (corners.size() >= 3)
        corners = cutSide(corners, PolygonCorner::kX, true, left);
    if (corners.size() >= 3)
        corners = cutSide(corners, PolygonCorner::kX, false, right);
    if (corners.size() >= 3)
        corners = cutSide(corners, PolygonCorner::kY, true, top);
    if (corners.size() >= 3)
        corners = cutSide(corners, PolygonCorner::kY, false, bottom);
    return corners;
}

void putOnScreen(const View &view, std::vector<PolygonCorner> &corners) {
    for (PolygonCorner &corner : corners) {
        const Fixed z = corner.at[PolygonCorner::kZ];
        const auto onScreen = [&](size_t axis) {
            return toWhole(divide(multiply(corner.at[axis], view.frame().focal()), z));
        };
        corner.at[PolygonCorner::kX] = onScreen(PolygonCorner::kX) + view.frame().middleX;
        corner.at[PolygonCorner::kY] = onScreen(PolygonCorner::kY) + view.middleRow();
    }
}

// 0x637f0, 0x63910, 0x63a30, 0x63bbc, 0x63d5c, 0x63ef8, 0x640a4, 0x64288, 0x64498, 0x64594
bool EdgeWalk::start(size_t corner) {
    const size_t along = size_t(_along);
    const size_t across = along == PolygonCorner::kX ? PolygonCorner::kY : PolygonCorner::kX;
    while (corner != _last) {
        _next = (corner + _corners.size() + size_t(_direction)) % _corners.size();
        const PolygonCorner &from = _corners[corner];
        const PolygonCorner &to = _corners[_next];
        _left = to.at[along] - from.at[along] + (to.at[along] == _edge ? 1 : 0);
        if (_left <= 0) {
            corner = _next;
            continue;
        }
        const Fixed length = fromWhole(_left);
        const Fixed perPixel = divide(kOne, length);
        const auto slope = [&](Fixed change, bool divides) {
            return divides ? divide(change, length) : multiply(change, perPixel);
        };
        now = from;
        now.at[PolygonCorner::kLight] = std::clamp(from.at[PolygonCorner::kLight], 0, kFullLight);
        _across = fromWhole(from.at[across]);
        for (size_t i = PolygonCorner::kZ; i < now.at.size(); ++i)
            _slope.at[i] = slope(subtract(to.at[i], now.at[i]), _divides || (i == PolygonCorner::kZ && _direction < 0));
        _slope.at[across] = slope(fromWhole(to.at[across] - from.at[across]), _divides);
        return true;
    }
    return false;
}

bool EdgeWalk::step() {
    if (--_left <= 0)
        return start(_next);
    const size_t along = size_t(_along);
    const size_t across = along == PolygonCorner::kX ? PolygonCorner::kY : PolygonCorner::kX;
    ++now.at[along];
    _across = add(_across, _slope.at[across]);
    now.at[across] = toWhole(_across);
    for (size_t i = PolygonCorner::kZ; i < now.at.size(); ++i)
        now.at[i] = add(now.at[i], _slope.at[i]);
    now.at[PolygonCorner::kLight] = std::clamp(now.at[PolygonCorner::kLight], 0, kFullLight);
    return true;
}

} // namespace reluva::jedi
