// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/collision.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

// Whether the spans a to b and c to d share a place, whichever way each goes.
bool overlap(Fixed a, Fixed b, Fixed c, Fixed d) {
    return std::max(a, b) >= std::min(c, d) && std::max(c, d) >= std::min(a, b);
}

// Whether part / whole is from 0 to 1.
bool isPartOf(Fixed part, Fixed whole) {
    return whole > 0 ? part >= 0 && part <= whole : whole < 0 && part <= 0 && part >= whole;
}

// Above 0 for a place on the inner side of a line, by how far.
Fixed distanceFrom(const Obstacle &line, const Level::Vertex &place) {
    return subtract(multiply(subtract(place.x, line.place.x), line.directionZ),
                    multiply(subtract(place.z, line.place.z), line.directionX));
}

Fixed distanceAlong(const Obstacle &line, const Level::Vertex &place) {
    return add(multiply(subtract(place.x, line.place.x), line.directionX),
               multiply(subtract(place.z, line.place.z), line.directionZ));
}

Obstacle lineOf(const SceneSector &sector, const SceneWall &wall) {
    return {wall.directionX, wall.directionZ, sector.vertices[size_t(wall.left)], wall.angle, {}, -1};
}

bool isNear(const SceneObject &object, const Level::Vertex &place, Fixed reach) {
    return std::abs(subtract(object.place.x, place.x)) < reach && std::abs(subtract(object.place.z, place.z)) < reach;
}

// The side of an object's box that a move comes to (0x5b1c8).
Obstacle sideOfBox(const SceneObject &object, const Level::Vertex &from, const Level::Vertex &to) {
    const Fixed dx = subtract(to.x, from.x);
    const Fixed dz = subtract(to.z, from.z);
    const Fixed length = distanceOf(dx, dz);
    const bool east = dx >= 0;
    const bool north = dz >= 0;
    const Fixed r = object.radius;
    const Fixed west = subtract(object.place.x, r);
    const Fixed south = subtract(object.place.z, r);
    const Fixed farX = add(object.place.x, r);
    const Fixed farZ = add(object.place.z, r);
    const Obstacle path{divide(dx, length), divide(dz, length), to, 0, {}, -1};
    const bool right = distanceFrom(path, {east ? west : farX, north ? south : farZ}) >= 0;
    if ((right != east) == north) {
        return north ? Obstacle{kOne, 0, {west, south}, kQuarterTurn - 1, {}, -1}
                     : Obstacle{-kOne, 0, {farX, farZ}, 3 * kQuarterTurn - 1, {}, -1};
    }
    return east ? Obstacle{0, -kOne, {west, farZ}, 2 * kQuarterTurn - 1, {}, -1}
                : Obstacle{0, kOne, {farX, south}, 0, {}, -1};
}

} // namespace

std::optional<Level::Vertex> LinePath::crossing(const Level::Vertex &left, const Level::Vertex &right) const {
    if (!overlap(_from.x, _to.x, left.x, right.x) || !overlap(_from.z, _to.z, left.z, right.z))
        return std::nullopt;
    const Fixed dx = subtract(_to.x, _from.x);
    const Fixed dz = subtract(_to.z, _from.z);
    const Fixed wallX = subtract(left.x, right.x);
    const Fixed wallZ = subtract(left.z, right.z);
    const Fixed startX = subtract(_from.x, left.x);
    const Fixed startZ = subtract(_from.z, left.z);
    const Fixed whole = subtract(multiply(dz, wallX), multiply(dx, wallZ));
    const Fixed along = subtract(multiply(wallZ, startX), multiply(wallX, startZ));
    const Fixed alongWall = subtract(multiply(dx, startZ), multiply(dz, startX));
    if (!isPartOf(along, whole) || !isPartOf(alongWall, whole))
        return std::nullopt;
    const Fixed part = divide(along, whole);
    return Level::Vertex{add(multiply(part, dx), _from.x), add(multiply(part, dz), _from.z)};
}

int LinePath::next(int sector) {
    if (_from.x == _to.x && _from.z == _to.z)
        return -1;
    const SceneSector &own = _scene.sectors[size_t(sector)];
    int nearest = -1;
    _distance = Stand::kFar;
    for (size_t i = 0; i < own.walls.size(); ++i) {
        const SceneWall &wall = own.walls[i];
        if (std::ranges::find(_crossed, WallPlace{sector, int(i)}) != _crossed.end())
            continue;
        const auto place = crossing(own.vertices[size_t(wall.left)], own.vertices[size_t(wall.right)]);
        if (!place)
            continue;
        // One that starts on a wall and goes inwards doesn't cross it.
        const Fixed inwards = subtract(multiply(subtract(_to.x, _from.x), wall.directionZ),
                                       multiply(subtract(_to.z, _from.z), wall.directionX));
        if (place->x == _from.x && place->z == _from.z && inwards >= 0)
            continue;
        const Fixed distance = roughDistance(subtract(place->x, _from.x), subtract(place->z, _from.z));
        if (distance >= _distance)
            continue;
        _distance = distance;
        _place = *place;
        nearest = int(i);
    }
    if (nearest >= 0) {
        _crossed.push_back({sector, nearest});
        const SceneWall &wall = own.walls[size_t(nearest)];
        if (wall.next >= 0)
            _crossed.push_back({wall.next, wall.mirror});
    }
    return nearest;
}

Footing Collision::stand(int sector, const Stand &where) {
    _where = where;
    _found = Footing();
    std::fill(_seen.begin(), _seen.end(), false);
    _found.fits = enter(sector, false);
    return std::exchange(_found, Footing());
}

// 0x5b47c. What an opening leads to stops one as a wall in the opening would.
bool Collision::enter(int sector, bool always) {
    const SceneSector &own = _scene.sectors[size_t(sector)];
    const Fixed second = add(own.floorHeight, own.secondHeight);
    const bool isUnder = own.secondHeight < 0 && _where.y > own.footing();
    const Fixed floor = isUnder ? own.solidFloor() : own.footing();
    const Fixed ceiling = isUnder ? second : own.solidCeiling();
    if (ceiling > _found.ceiling) {
        _found.ceiling = ceiling;
        _found.ceilingSector = sector;
    }
    if (floor < _found.floor) {
        _found.floor = floor;
        _found.floorSector = sector;
    }
    _found.plainFloor = std::min(_found.plainFloor, own.solidFloor());
    _found.plainCeiling = std::max(_found.plainCeiling, own.solidCeiling());
    if (!always && (_found.floor < _where.step || _found.ceiling > _where.top ||
                    std::abs(subtract(_found.floor, _found.ceiling)) < _where.room || floor > _where.deepest))
        return false;
    if (const int object = objectInWay(own); object >= 0) {
        _found.obstacle = sideOfBox(_scene.objects[size_t(object)], {_where.from.x, _where.from.z}, _where.to);
        _found.obstacle->object = object;
        return false;
    }
    _seen[size_t(sector)] = true;
    const Level::Vertex from{_where.from.x, _where.from.z};
    for (size_t i = 0; i < own.walls.size(); ++i) {
        const SceneWall &wall = own.walls[i];
        if (!reaches(own, wall))
            continue;
        const auto stop = [&] {
            const int object = _found.obstacle ? _found.obstacle->object : -1;
            _found.obstacle = lineOf(own, wall);
            _found.obstacle->wall = {sector, int(i)};
            _found.obstacle->object = object;
            return false;
        };
        const SceneSector *next = Passage::isOpen(wall) ? &_scene.sectors[size_t(wall.next)] : nullptr;
        const bool isLevel = next && _where.from.y <= next->footing() && next->footing() <= _where.deepest &&
                             _where.top > next->solidCeiling();
        if (!isLevel) {
            // Only what comes from inside, and goes outwards, is stopped.
            const Fixed outwards = subtract(multiply(subtract(_where.to.x, from.x), wall.directionZ),
                                            multiply(subtract(_where.to.z, from.z), wall.directionX));
            if (distanceFrom(lineOf(own, wall), from) < 0 || outwards > 0)
                continue;
        }
        if (!next)
            return stop();
        const bool stepsOver = (wall.flags[2] & Passage::kMask) == Passage::kAlways;
        const Fixed step = next->secondHeight < 0 ? next->floorHeight : next->footing();
        if (!stepsOver && (step < _where.step || _where.top < next->solidCeiling()))
            return stop();
        if (_seen[size_t(wall.next)] || enter(wall.next, stepsOver))
            continue;
        return _found.obstacle && _found.obstacle->wall.wall >= 0 ? false : stop();
    }
    return true;
}

// Whether a wall is within a stand's radius, to its ends and that far past them.
bool Collision::reaches(const SceneSector &sector, const SceneWall &wall) const {
    const Obstacle line = lineOf(sector, wall);
    if (std::abs(distanceFrom(line, _where.to)) > _where.radius)
        return false;
    const Fixed along = distanceAlong(line, _where.to);
    return uint32_t(along) <= uint32_t(wall.span) ||
           uint32_t(add(along, _where.radius)) <= uint32_t(add(wall.span, 2 * _where.radius));
}

int Collision::objectInWay(const SceneSector &sector) {
    if (_where.passesObjects)
        return -1;
    for (const int index : sector.objects) {
        const SceneObject &object = _scene.objects[size_t(index)];
        if ((object.type & SceneObject::kItem) || object.radius == 0 ||
            (_where.from.x == object.place.x && _where.from.z == object.place.z))
            continue;
        const Fixed reach = add(object.radius, _where.radius);
        // One that's in it already may leave it.
        if (isNear(object, _where.to, reach) && subtract(object.place.y, object.height) < _where.y &&
            subtract(_where.y, _where.height) < object.place.y &&
            !isNear(object, {_where.from.x, _where.from.z}, reach))
            return index;
    }
    return -1;
}

void Collision::eachSector(int sector, const Stand &where, const std::function<void(int)> &visit) {
    _where = where;
    std::fill(_seen.begin(), _seen.end(), false);
    spread(sector, visit);
}

void Collision::spread(int sector, const std::function<void(int)> &visit) {
    _seen[size_t(sector)] = true;
    visit(sector);
    const SceneSector &own = _scene.sectors[size_t(sector)];
    for (const SceneWall &wall : own.walls)
        if (Passage::isOpen(wall) && !_seen[size_t(wall.next)] && reaches(own, wall))
            spread(wall.next, visit);
}

} // namespace reluva::jedi
