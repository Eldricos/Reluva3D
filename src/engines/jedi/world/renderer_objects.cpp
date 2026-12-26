// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What stands in a sector: which of it is in view, in what order it's
// drawn, and the sprites.

#include "engines/jedi/world/renderer.h"
#include "engines/jedi/world/sorting.h"

#include <algorithm>
#include <cstddef>

namespace reluva::jedi {

namespace {

constexpr size_t kMostObjects = 128; // in a sector
constexpr Fixed kNearest = kOne;
// A sprite is seen from one of 32 sides.
constexpr int kViewShift = 9;
// How many of them are kept for the weapon to turn towards (0x4c70e).
constexpr size_t kMostDrawn = 32;

} // namespace

// 0x517a0
bool SceneRenderer::isInView(const SceneObject &object, const Vector3 &place) const {
    if (object.kind == SceneObject::Kind::kUnseen || object.isHidden)
        return false;
    if (object.kind != SceneObject::Kind::kModel)
        return place.z >= kNearest;
    const Fixed radius = _scene.models[size_t(object.data)].radius;
    const Fixed far = add(place.z, radius);
    if (far < kNearest || add(place.x, radius) < -far || subtract(place.x, radius) > far)
        return false;
    if (subtract(place.z, radius) <= 0)
        return true;
    const auto column = [&](Fixed x) {
        return toWhole(divide(multiply(x, _view->frame().focal()), place.z)) + _view->frame().middleX;
    };
    return column(subtract(place.x, radius)) <= _window.right && column(add(place.x, radius)) >= _window.left;
}

// 0x5192c
std::vector<int> SceneRenderer::objectsInOrder(const SceneSector &sector) const {
    struct Placed {
        int object;
        bool isModel;
        bool isGround;
        Fixed z;
        Fixed distance;
    };
    std::vector<Placed> placed;
    for (const int i : sector.objects) {
        const SceneObject &object = _scene.objects[size_t(i)];
        const Vector3 place = _view->toView(object.place);
        if (placed.size() == kMostObjects || !isInView(object, place))
            continue;
        const bool isModel = object.kind == SceneObject::Kind::kModel;
        placed.push_back({i, isModel, isModel && _scene.models[size_t(object.data)].isGround, place.z,
                          isModel ? squareRoot(dot(place, place)) : 0});
    }
    // The farthest first, models by their distance and the rest by their depth.
    const auto isAfter = [](const Placed &a, const Placed &b) {
        if (a.isGround != b.isGround)
            return b.isGround;
        return a.isModel && b.isModel ? a.distance < b.distance : a.z < b.z;
    };
    sortAsOriginal(std::span(placed), isAfter);
    std::vector<int> order;
    order.reserve(placed.size());
    for (const Placed &p : placed)
        order.push_back(p.object);
    return order;
}

void SceneRenderer::drawObjects(const SceneSector &sector) {
    const std::vector<int> order = objectsInOrder(sector);
    if (order.empty())
        return;
    // An object may stick out over the opening it's seen through, unless
    // that's cut by a higher ceiling's or a lower floor's edge.
    const SceneSector *previous = _window.previous >= 0 ? &sectorOf(_window.previous) : nullptr;
    const int middle = _view->middleRow();
    const bool cutTop = !previous || (_window.top >= middle && middle <= _window.topMost) ||
                        previous->ceilingHeight > sector.ceilingHeight;
    const bool cutBottom = !previous || (_window.bottom <= middle && middle >= _window.bottomLeast) ||
                           previous->floorHeight < sector.floorHeight;
    _objectTops = cutTop ? _window.tops : _window.outerTops;
    _objectBottoms = cutBottom ? _window.bottoms : _window.outerBottoms;

    for (const int i : order) {
        const SceneObject &object = _scene.objects[size_t(i)];
        bool isDrawn = false;
        if (object.kind == SceneObject::Kind::kModel)
            isDrawn = drawModel(object, _scene.models[size_t(object.data)]);
        else if (object.kind == SceneObject::Kind::kFrame)
            isDrawn = drawSprite(object, _scene.frames[size_t(object.data)], _view->toView(object.place));
        else
            isDrawn = drawSprite(object, _scene.sprites[size_t(object.data)], _view->toView(object.place));
        if (isDrawn && _drawnObjects.size() < kMostDrawn)
            _drawnObjects.push_back(i);
    }
}

// 0x4c2dc
bool SceneRenderer::drawSprite(const SceneObject &object, const SceneSprite &sprite, const Vector3 &place) {
    if (object.action < 0 || size_t(object.action) >= sprite.actions.size())
        return false;
    const Vector3 toCamera = _view->camera().place - object.place;
    const int side = ((angleOf(toCamera.x, toCamera.z) - object.yaw) >> kViewShift) & (Sprite::kViews - 1);
    const std::vector<int> &frames = sprite.actions[size_t(object.action)].views[size_t(Sprite::kViews - 1 - side)];
    return object.frame >= 0 && size_t(object.frame) < frames.size() &&
           drawFrame(object, sprite, sprite.frames[size_t(frames[size_t(object.frame)])], place);
}

// 0x4c320
bool SceneRenderer::drawFrame(const SceneObject &object, const SceneSprite &sprite, const SceneFrame &frame,
                              const Vector3 &place) {
    const Picture &cell = sprite.cells[size_t(frame.cell)];
    const Fixed perDepth = divide(kOne, place.z);
    const auto onScreen = [&](Fixed value) { return multiply(multiply(value, _view->frame().focal()), perDepth); };
    const Fixed leftX = subtract(place.x, frame.x);
    const Fixed topY = subtract(place.y, subtract(frame.h, frame.y));
    const Fixed left = add(fromWhole(_view->frame().middleX), onScreen(leftX));
    const Fixed right = add(fromWhole(_view->frame().middleX), onScreen(add(leftX, frame.w)));
    const Fixed top = add(_view->middle(), onScreen(topY));
    const Fixed bottom = add(_view->middle(), onScreen(add(topY, frame.h)));
    if (toWhole(left) > _window.right || toWhole(right) < _window.left || toWhole(top) > _window.bottom ||
        toWhole(bottom) < _window.top || toWhole(left) > toWhole(right))
        return false;

    const Fixed stepV = divide(fromWhole(cell.h), add(subtract(bottom, top), kOne));
    const Fixed stepU = divide(fromWhole(cell.w), add(subtract(right, left), kOne));
    const int first = std::max(toWhole(left), _window.spriteLeft);
    const int last = std::min(toWhole(right), _window.spriteRight);
    Fixed u = first > toWhole(left) ? multiply(stepU, fromWhole(first - toWhole(left))) : 0;
    const uint8_t *shades = object.shines ? nullptr : shadesAt(place.z, 0);
    bool isDrawn = false;
    for (int x = first; x <= last; ++x, u = add(u, stepU)) {
        if (place.z >= (*_depths)[size_t(x)])
            continue;
        const int from = std::max(toWhole(top), (*_objectTops)[size_t(x)]);
        const int to = std::min(toWhole(bottom), (*_objectBottoms)[size_t(x)]);
        const int column = frame.flipped ? cell.w - 1 - (u >> 16) : u >> 16;
        if (from > to || column < 0 || column >= cell.w)
            continue;
        const Fixed v = multiply(fromWhole(toWhole(bottom) - to), stepV);
        drawColumn(x, from, to, {&cell.pixels[size_t(column) * size_t(cell.h)], cell.h, false, v, stepV, true}, shades);
        isDrawn = true;
    }
    return isDrawn;
}

} // namespace reluva::jedi
