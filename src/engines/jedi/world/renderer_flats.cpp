// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Floors, ceilings and skies.

#include "engines/jedi/world/scene_drawer.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace reluva::jedi {

namespace {

// Textures of floors and ceilings are 64 pixels each way, 8 to a distance of 1.
constexpr int kFlatShift = 3;
constexpr uint32_t kFlatSize = 64;

// The original puts pixels in the card's memory four at a time, so what
// is left at the start of a row is drawn last, from the pixels of the
// texture beside the right ones: one is passed over, and the next used
// twice unless it's in full light or can be seen through.
constexpr int kPixelsAtATime = 4;

// How far along a sky a column looks from the middle one, in pixels
// (0x8b240). The original works it out before it reads a level, so that a
// whole turn is always 1024, even in JABSHIP, whose sky is 256.
Fixed skyPixels(const Frame &frame, int column) {
    constexpr double kWholeTurn = 6.283185307;
    constexpr Fixed kPixelsAround = fromWhole(1024);
    const double angle = maths::atan(double(column - frame.middleX) / frame.distance);
    return multiply(int(angle / kWholeTurn * kFullTurn) * 4, kPixelsAround);
}

} // namespace

// 0x8b2b0, 0x8b7b4
template<typename Number>
void SceneDrawer<Number>::drawFlat(const SceneSector &sector, Flat flat) {
    const bool isFloor = flat == Flat::kFloor;
    const Covering &covering = isFloor ? sector.floor : sector.ceiling;
    const Vector3 &eye = _view->camera().place;
    const FlatPlane plane{textureOf(covering.texture),
                          toNumber<Number>(subtract(isFloor ? sector.floorHeight : sector.ceilingHeight, eye.y)),
                          toNumber<Number>(covering.x), toNumber<Number>(covering.y), false};
    if (!plane.texture)
        return;
    const int last = isFloor ? _window.bottom : _window.lastCeiling;
    for (int row = isFloor ? _window.firstFloor : _window.top; row <= last; ++row)
        drawFlatRow(flat, row, plane);
}

// Finds where the row is clear of the walls. Seen from the floor, a wall
// stops a row that's over its foot; from the ceiling, one under its head.
template<typename Number>
void SceneDrawer<Number>::drawFlatRow(Flat flat, int row, const FlatPlane &plane) {
    const bool isFloor = flat == Flat::kFloor;
    const Row &ends = isFloor ? _floorStarts : _ceilingEnds;
    const auto isPast = [&](const Edge &edge) { return isFloor ? row > edge.bottomMost : row < edge.topLeast; };
    const auto isStopped = [&](const Edge &edge) { return isFloor ? row <= edge.bottomLeast : row >= edge.topMost; };
    const auto clearsRightwards = [&](const Edge &edge) {
        return isFloor ? edge.bottom.slope < 0 : edge.top.slope > 0;
    };
    const auto isClear = [&](int x) { return isFloor ? ends[size_t(x)] <= row : ends[size_t(x)] >= row; };

    int x = _window.left;
    size_t i = 0;
    while (i < _edges.size()) {
        int first = -1;
        while (first < 0) {
            const Edge &edge = _edges[i];
            if (isPast(edge)) {
                first = x;
                x = edge.right + 1;
                ++i;
            } else if (isStopped(edge)) {
                x = edge.right + 1;
                if (++i == _edges.size())
                    return;
            } else if (clearsRightwards(edge)) {
                for (first = edge.left; first < _window.right && !isClear(first);)
                    ++first;
                x = edge.right + 1;
                ++i;
            } else {
                first = x;
            }
        }
        int end = -1;
        while (end < 0) {
            if (i == _edges.size()) {
                end = x;
                break;
            }
            const Edge &edge = _edges[i];
            if (isPast(edge)) {
                x = edge.right + 1;
                ++i;
            } else if (isStopped(edge)) {
                end = x;
                x = edge.right + 1;
                ++i;
            } else if (isFloor ? edge.bottom.slope > 0 : edge.top.slope < 0) {
                for (end = edge.left; end < _window.right && isClear(end);)
                    ++end;
                x = edge.right + 1;
                ++i;
            } else {
                end = x;
            }
        }
        int last = end - 1;
        if (trim(row, first, last))
            drawSpan(row, first, last, plane, last);
    }
}

// Cuts a row to the window, whose own rows needn't be level (0x514c0).
template<typename Number>
bool SceneDrawer<Number>::trim(int row, int &first, int &last) const {
    if (first > _window.right || last < _window.left)
        return false;
    first = std::max(first, _window.left);
    last = std::min(last, _window.right);
    const auto isOutside = [&](int x) {
        return row < (*_window.tops)[size_t(x)] || row > (*_window.bottoms)[size_t(x)];
    };
    while (first <= last && isOutside(first))
        ++first;
    while (first <= last && isOutside(last))
        --last;
    return first <= last;
}

template<typename Number>
void SceneDrawer<Number>::drawSpan(int row, int first, int last, const FlatPlane &plane, int turnedAt) {
    if constexpr (!std::is_same_v<Number, Fixed>)
        return drawFineSpan(row, first, last, plane);
    else
        drawExactSpan(row, first, last, plane, turnedAt);
}

// 0x7b780, 0x7d58a; seen through, 0x818d5, 0x83bf9
template<>
void SceneDrawer<Fixed>::drawExactSpan(int row, int first, int last, const FlatPlane &plane, int turnedAt) {
    const Fixed perRow = _view->perRow(row);
    const Fixed ahead = multiply(plane.height, _view->distance());
    const Fixed sinHeight = -multiply(plane.height, _view->sinYaw());
    const Fixed cosHeight = -multiply(plane.height, _view->cosYaw());
    const Fixed across = fromWhole(turnedAt - _view->frame().middleX);
    const Vector3 &eye = _view->camera().place;
    const Fixed alongZ = multiply(subtract(multiply(_view->cosYaw(), ahead), multiply(sinHeight, across)), perRow);
    const Fixed alongX = multiply(add(multiply(cosHeight, across), multiply(_view->sinYaw(), ahead)), perRow);
    // Both ways' whole pixels and fractions go in one number, 64 pixels to its half.
    const auto pack = [](Fixed z, Fixed x) {
        const uint32_t u = uint32_t(z) << kFlatShift;
        const uint32_t v = uint32_t(x) << kFlatShift;
        return ((u << 10) & 0xffff0000u) | ((v >> 6) & 0xffffu);
    };
    const uint32_t start = pack(subtract(alongZ, subtract(plane.z, eye.z)), subtract(alongX, subtract(eye.x, plane.x)));
    const uint32_t step = pack(multiply(sinHeight, perRow), -multiply(cosHeight, perRow));

    const Bitmap::Part &texture = *plane.texture;
    const uint32_t mask = uint32_t(texture.picture.pixels.size()) - 1;
    const uint8_t *shades = shadesAt(multiply(ahead, perRow), 0);
    const bool repeats = shades && !plane.seeThrough;
    const auto put = [&](int x, uint32_t steps) {
        const uint32_t at = start + step * steps;
        const uint8_t color = texture.picture.pixels[(((at >> 10) * kFlatSize) | (at >> 26)) & mask];
        if (color != 0 || !plane.seeThrough)
            *pixelAt(x, row) = shades ? shades[color] : color;
    };
    const int count = last - first + 1;
    const int loose = std::min((kPixelsAtATime - first % kPixelsAtATime) % kPixelsAtATime, count);
    const int even = count - loose;
    for (int i = 0; i < even; ++i)
        put(last - i, uint32_t(i));
    const int from = even > 0 ? even + 1 : 0;
    for (int i = 0; i < loose; ++i)
        put(first + loose - 1 - i, uint32_t(from + (repeats ? i / 2 : i)));
}

template<>
void SceneDrawer<Fine>::drawFineSpan(int row, int first, int last, const FlatPlane &plane) {
    // The horizon's own row is as far off as half a row from it.
    const Fine rows = std::max(std::abs(row - _view->middle()), 0.5);
    const Fine ahead = std::abs(plane.height) * _view->distance() / rows;
    const Fine perColumn = std::abs(plane.height) / rows;
    const Fine across = (first - _view->frame().middleX) * perColumn;
    const Vector3 &eye = _view->camera().place;
    const Fine z = ahead * _view->cosYaw() + across * _view->sinYaw() + toDouble(eye.z) - plane.z;
    const Fine x = ahead * _view->sinYaw() - across * _view->cosYaw() - toDouble(eye.x) + plane.x;

    // A whole texture fills a number's 32 bits, so that it goes round by itself.
    const auto along = [](Fine distance) {
        const Fine textures = distance * (1 << kFlatShift) / kFlatSize;
        return uint32_t(uint64_t((textures - std::floor(textures)) * 4294967296.0));
    };
    constexpr int kToPixel = 26;
    uint32_t u = along(z);
    uint32_t v = along(x);
    const uint32_t stepU = along(_view->sinYaw() * perColumn);
    const uint32_t stepV = along(-_view->cosYaw() * perColumn);
    const std::vector<uint8_t> &pixels = plane.texture->picture.pixels;
    const uint32_t mask = uint32_t(pixels.size()) - 1;
    const uint8_t *shades = shadesAt(toFixed(ahead), 0);
    uint8_t *to = pixelAt(first, row);
    for (int column = first; column <= last; ++column, ++to, u += stepU, v += stepV) {
        const uint8_t color = pixels[((v >> kToPixel) * kFlatSize | u >> kToPixel) & mask];
        if (color != 0 || !plane.seeThrough)
            *to = shades ? shades[color] : color;
    }
}

// 0x8d0e8, 0x8d314, and with Level::kSectorLevelSky 0x8d550, 0x8d770
template<typename Number>
void SceneDrawer<Number>::drawSky(const SceneSector &sector, Flat flat) {
    const bool isFloor = flat == Flat::kFloor;
    const bool isLevel = (sector.flags[0] & Level::kSectorLevelSky) != 0;
    if (!isLevel && (isFloor ? _window.firstFloor > _window.bottom : _window.lastCeiling < _window.top))
        return;
    const Covering &covering = isFloor ? sector.floor : sector.ceiling;
    const Bitmap::Part *texture = textureOf(covering.texture);
    if (!texture)
        return;
    const Picture &picture = texture->picture;
    const Camera &camera = _view->camera();
    const Fixed turned = add(multiply(camera.yaw * 4, _scene.parallaxX), covering.x);
    const Fixed raised = subtract(covering.y, multiply(camera.pitch * 4, _scene.parallaxY));
    const Frame &frame = _view->frame();
    const Number step = frame.template unscaled<Number>();
    for (int x = _window.left; x <= _window.right; ++x) {
        int top = (*_window.tops)[size_t(x)];
        int bottom = (*_window.bottoms)[size_t(x)];
        if (isFloor)
            top = std::max(top, isLevel ? _view->middleRow() : _floorStarts[size_t(x)]);
        else
            bottom = std::min(bottom, isLevel ? _view->middleRow() - 1 : _ceilingEnds[size_t(x)]);
        if (top > bottom)
            continue;
        const Fixed u = add(turned, skyPixels(frame, x));
        const size_t column = size_t((u >> 16) & (picture.w - 1));
        drawColumn(x, top, bottom,
                   {&picture.pixels[column * size_t(picture.h)], picture.h, true,
                    subtract(subtract(fromWhole(picture.h - 1 - kScreenHeight / 2),
                                      toFixed(multiply(wholeNumber<Number>(bottom - frame.middleY), step))),
                             raised),
                    toFixed(step), false},
                   nullptr);
    }
}

template void SceneDrawer<Fixed>::drawFlat(const SceneSector &sector, Flat flat);
template void SceneDrawer<Fixed>::drawSky(const SceneSector &sector, Flat flat);
template void SceneDrawer<Fixed>::drawSpan(int row, int first, int last, const FlatPlane &plane, int turnedAt);
template bool SceneDrawer<Fixed>::trim(int row, int &first, int &last) const;
template void SceneDrawer<Fine>::drawFlat(const SceneSector &sector, Flat flat);
template void SceneDrawer<Fine>::drawSky(const SceneSector &sector, Flat flat);
template void SceneDrawer<Fine>::drawSpan(int row, int first, int last, const FlatPlane &plane, int turnedAt);
template bool SceneDrawer<Fine>::trim(int row, int &first, int &last) const;

} // namespace reluva::jedi
