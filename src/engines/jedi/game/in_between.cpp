// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/in_between.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

// What goes farther in a frame was put elsewhere, as by a chute, or a
// texture that has gone round begins again.
constexpr int64_t kFarthest = 20 * kOne;

bool isStep(Fixed from, Fixed to) {
    return std::abs(int64_t(to) - from) <= kFarthest;
}

bool isStep(const Vector3 &from, const Vector3 &to) {
    return isStep(from.x, to.x) && isStep(from.y, to.y) && isStep(from.z, to.z);
}

} // namespace

Fixed InBetween::between(Fixed from, Fixed to, double part) {
    return Fixed(from + int64_t(std::floor(double(int64_t(to) - from) * part + 0.5)));
}

void InBetween::move(Fixed &at, Fixed from) {
    if (at != from && isStep(from, at))
        _moves.push_back({&at, from, at});
}

void InBetween::take(const Mission &mission) {
    moveTo(1);
    _moves.clear();
    const Scene &scene = mission.scene();
    std::swap(_scene.sectors, _sectorsBefore);
    std::swap(_scene.objects, _objectsBefore);
    _scene.sectors = scene.sectors;
    _scene.objects = scene.objects;
    for (size_t i = 0; i < _scene.sectors.size(); ++i)
        takeSector(_scene.sectors[i], _sectorsBefore[i]);
    for (size_t i = 0; i < std::min(_scene.objects.size(), _objectsBefore.size()); ++i)
        takeObject(_scene.objects[i], _objectsBefore[i]);
    _from = _to;
    _to = mission.camera();
    if (_from.sector < 0 || !isStep(_from.place, _to.place))
        _from = _to;
}

void InBetween::takeSector(SceneSector &now, const SceneSector &before) {
    move(now.floorHeight, before.floorHeight);
    move(now.ceilingHeight, before.ceilingHeight);
    const auto moveCovering = [this](Covering &at, const Covering &from) {
        move(at.x, from.x);
        move(at.y, from.y);
    };
    moveCovering(now.floor, before.floor);
    moveCovering(now.ceiling, before.ceiling);
    for (size_t i = 0; i < now.vertices.size(); ++i) {
        move(now.vertices[i].x, before.vertices[i].x);
        move(now.vertices[i].z, before.vertices[i].z);
    }
    for (size_t i = 0; i < now.walls.size(); ++i) {
        SceneWall &wall = now.walls[i];
        const SceneWall &was = before.walls[i];
        moveCovering(wall.middle, was.middle);
        moveCovering(wall.top, was.top);
        moveCovering(wall.bottom, was.bottom);
        moveCovering(wall.sign, was.sign);
        // Pixels, 8 to a distance of 1, which the heights' own limit is for.
        for (Fixed SceneWall::*height : {&SceneWall::middleHeight, &SceneWall::topHeight, &SceneWall::bottomHeight})
            if (wall.*height != was.*height && std::abs(int64_t(wall.*height) - was.*height) <= 8 * kFarthest)
                _moves.push_back({&(wall.*height), was.*height, wall.*height});
    }
}

void InBetween::takeObject(SceneObject &now, const SceneObject &before) {
    // Another may have taken its place in the list.
    if (now.sector < 0 || before.sector < 0 || now.kind != before.kind || now.data != before.data ||
        now.type != before.type || !isStep(before.place, now.place))
        return;
    move(now.place.x, before.place.x);
    move(now.place.y, before.place.y);
    move(now.place.z, before.place.z);
    if (now.kind != SceneObject::Kind::kModel)
        return;
    for (Vector3 Matrix3::*axis : {&Matrix3::x, &Matrix3::y, &Matrix3::z})
        for (Fixed Vector3::*part : {&Vector3::x, &Vector3::y, &Vector3::z})
            move(now.turn.*axis.*part, before.turn.*axis.*part);
}

void InBetween::moveTo(double part) {
    for (const Move &one : _moves)
        *one.at = between(one.from, one.to, part);
    _camera = _to;
    _camera.place = {between(_from.place.x, _to.place.x, part), between(_from.place.y, _to.place.y, part),
                     between(_from.place.z, _to.place.z, part)};
    _camera.yaw = _from.yaw + between(0, turnBetween(_from.yaw, _to.yaw), part);
    _camera.pitch = between(_from.pitch, _to.pitch, part);
    // It has to be where its sector is, or nothing of that is in front of it.
    if (_from.sector != _to.sector && part < 1 &&
        !_scene.sectors[size_t(_to.sector)].has({_camera.place.x, _camera.place.z}))
        _camera.sector = _from.sector;
}

} // namespace reluva::jedi
