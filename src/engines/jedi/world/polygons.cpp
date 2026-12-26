// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/polygons.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <type_traits>

namespace reluva::jedi {

namespace {

// What is nearer is cut off, or moved. At the edges of a wide view, a wall
// that the player stands against is nearer than the original's 1.
template<typename Number>
constexpr Number kNearest = std::is_same_v<Number, Fixed> ? wholeNumber<Number>(1) : Number(1) / 64;
template<typename Number>
constexpr Number kFullLight = wholeNumber<Number>(31);

Fixed size(Fixed value) {
    return value < 0 ? Fixed(-uint32_t(value)) : value;
}
Fine size(Fine value) {
    return std::abs(value);
}

// Whether a is below, equal to or above b, by its sign.
int64_t compare(Fixed a, Fixed b) {
    return int64_t(a) - b;
}
Fine compare(Fine a, Fine b) {
    return a - b;
}

template<typename Number>
PolygonCornerOf<Number> between(const PolygonCornerOf<Number> &a, const PolygonCornerOf<Number> &b, Number part) {
    PolygonCornerOf<Number> out;
    for (size_t i = 0; i < out.at.size(); ++i)
        out.at[i] = add(a.at[i], multiply(subtract(b.at[i], a.at[i]), part));
    return out;
}

// Goes round the corners, keeping those within, and putting one where an
// edge goes out or comes in.
template<typename Corner, typename Limit, typename Meet>
std::vector<Corner> cut(const std::vector<Corner> &corners, size_t axis, bool isLeast, Limit limitOf, Meet meet) {
    std::vector<Corner> out;
    for (size_t i = 0; i < corners.size(); ++i) {
        const Corner &from = corners[i == 0 ? corners.size() - 1 : i - 1];
        const Corner &to = corners[i];
        const auto past = [&](const Corner &c) {
            const auto over = compare(c.at[axis], limitOf(c));
            return isLeast ? over : -over;
        };
        const auto first = past(from);
        const auto second = past(to);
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
template<typename Number, typename Slope>
std::vector<PolygonCornerOf<Number>> cutSide(const std::vector<PolygonCornerOf<Number>> &corners, size_t axis,
                                             bool isLeast, Slope slope) {
    using PolygonCorner = PolygonCornerOf<Number>;
    constexpr size_t kZ = PolygonCorner::kZ;
    return cut(
        corners, axis, isLeast, [&](const PolygonCorner &c) { return slope(c.at[kZ]); },
        [&](const PolygonCorner &from, const PolygonCorner &to) {
            const Number da = subtract(to.at[axis], from.at[axis]);
            const Number dz = subtract(to.at[kZ], from.at[kZ]);
            const Number product = subtract(multiply(from.at[axis], to.at[kZ]), multiply(to.at[axis], from.at[kZ]));
            const Number divisor = subtract(slope(dz), da);
            const Number z = divisor != 0 ? divide(product, divisor) : product;
            const Number a = slope(z);
            const Number part =
                size(dz) > size(da) ? divide(subtract(z, from.at[kZ]), dz) : divide(subtract(a, from.at[axis]), da);
            PolygonCorner met = between(from, to, part);
            met.at[axis] = a;
            met.at[kZ] = z;
            return met;
        });
}

} // namespace

template<typename Number>
std::vector<PolygonCornerOf<Number>> cutToView(const ViewOf<Number> &view,
                                               std::vector<PolygonCornerOf<Number>> corners) {
    using PolygonCorner = PolygonCornerOf<Number>;
    constexpr Number kNear = kNearest<Number>;
    constexpr size_t kZ = PolygonCorner::kZ;
    corners = cut(
        corners, kZ, true, [](const PolygonCorner &) { return kNear; },
        [](const PolygonCorner &from, const PolygonCorner &to) {
            PolygonCorner met =
                between(from, to, divide(subtract(kNear, from.at[kZ]), subtract(to.at[kZ], from.at[kZ])));
            met.at[kZ] = kNear;
            return met;
        });
    const auto left = [&](Number z) { return subtract(Number(0), multiply(view.sideSlope(), z)); };
    const auto right = [&](Number z) { return multiply(view.sideSlope(), z); };
    const auto top = [&](Number z) { return multiply(view.topSlope(), z); };
    const auto bottom = [&](Number z) { return multiply(view.bottomSlope(), z); };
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

template<typename Number>
void putOnScreen(const ViewOf<Number> &view, std::vector<PolygonCornerOf<Number>> &corners) {
    constexpr size_t kX = PolygonCornerNumbers::kX;
    constexpr size_t kY = PolygonCornerNumbers::kY;
    for (PolygonCornerOf<Number> &corner : corners) {
        const Number z = corner.at[PolygonCornerNumbers::kZ];
        const auto onScreen = [&](size_t axis) { return divide(multiply(corner.at[axis], view.distance()), z); };
        corner.at[kX] = Number(toWhole(onScreen(kX)) + view.frame().middleX);
        if constexpr (std::is_same_v<Number, Fixed>)
            corner.at[kY] = toWhole(onScreen(kY)) + view.middleRow();
        else
            corner.at[kY] = toWhole(onScreen(kY) + view.middle());
    }
}

// 0x637f0, 0x63910, 0x63a30, 0x63bbc, 0x63d5c, 0x63ef8, 0x640a4, 0x64288, 0x64498, 0x64594
template<typename Number>
bool EdgeWalk<Number>::start(size_t corner) {
    const size_t along = size_t(_along);
    const size_t across = along == PolygonCorner::kX ? PolygonCorner::kY : PolygonCorner::kX;
    while (corner != _last) {
        _next = (corner + _corners.size() + size_t(_direction)) % _corners.size();
        const PolygonCorner &from = _corners[corner];
        const PolygonCorner &to = _corners[_next];
        _left = to.pixel(along) - from.pixel(along) + (to.pixel(along) == _edge ? 1 : 0);
        if (_left <= 0) {
            corner = _next;
            continue;
        }
        const Number length = wholeNumber<Number>(_left);
        const Number perPixel = divide(wholeNumber<Number>(1), length);
        const auto slope = [&](Number change, bool divides) {
            return divides ? divide(change, length) : multiply(change, perPixel);
        };
        now = from;
        now.at[PolygonCorner::kLight] = std::clamp(from.at[PolygonCorner::kLight], Number(0), kFullLight<Number>);
        _across = wholeNumber<Number>(from.pixel(across));
        for (size_t i = PolygonCorner::kZ; i < now.at.size(); ++i)
            _slope.at[i] = slope(subtract(to.at[i], now.at[i]), _divides || (i == PolygonCorner::kZ && _direction < 0));
        _slope.at[across] = slope(wholeNumber<Number>(to.pixel(across) - from.pixel(across)), _divides);
        return true;
    }
    return false;
}

template<typename Number>
bool EdgeWalk<Number>::step() {
    if (--_left <= 0)
        return start(_next);
    const size_t along = size_t(_along);
    const size_t across = along == PolygonCorner::kX ? PolygonCorner::kY : PolygonCorner::kX;
    ++now.at[along];
    _across = add(_across, _slope.at[across]);
    now.at[across] = Number(toWhole(_across));
    for (size_t i = PolygonCorner::kZ; i < now.at.size(); ++i)
        now.at[i] = add(now.at[i], _slope.at[i]);
    now.at[PolygonCorner::kLight] = std::clamp(now.at[PolygonCorner::kLight], Number(0), kFullLight<Number>);
    return true;
}

template std::vector<PolygonCornerOf<Fixed>> cutToView(const View &view, std::vector<PolygonCornerOf<Fixed>> corners);
template std::vector<PolygonCornerOf<Fine>> cutToView(const ViewOf<Fine> &view,
                                                      std::vector<PolygonCornerOf<Fine>> corners);
template void putOnScreen(const View &view, std::vector<PolygonCornerOf<Fixed>> &corners);
template void putOnScreen(const ViewOf<Fine> &view, std::vector<PolygonCornerOf<Fine>> &corners);
template class EdgeWalk<Fixed>;
template class EdgeWalk<Fine>;

} // namespace reluva::jedi
