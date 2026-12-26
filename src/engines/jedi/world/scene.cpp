// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/scene.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <utility>

namespace reluva::jedi {

namespace {

// A distance of 1 is 8 of a wall's pixels.
constexpr int kWallPixels = 8;

// How much farther an open sky or pit goes than it's drawn.
constexpr Fixed kOpenDepth = 100 * kOne;

enum class Side { kLeft, kOn, kRight };

// Which side of a line a place is on, for z between its ends' (0x57dc8).
Side sideOf(const Level::Vertex &a, const Level::Vertex &b, Fixed x, Fixed z) {
    const auto [west, east] = a.x < b.x ? std::pair(a, b) : std::pair(b, a);
    if (west.x == east.x)
        return x < west.x ? Side::kLeft : x > west.x ? Side::kRight : Side::kOn;
    if (x > east.x)
        return Side::kRight;
    const Fixed place = multiply(subtract(x, west.x), std::abs(subtract(b.z, a.z)));
    const Fixed line = multiply(std::abs(subtract(z, west.z)), subtract(east.x, west.x));
    return place < line ? Side::kLeft : place > line ? Side::kRight : Side::kOn;
}

// Whether there's an odd number of walls to the right of a place; one on
// a wall is within.
bool isWithin(const SceneSector &sector, Fixed x, Fixed z) {
    const auto start = [&](const SceneWall &wall) { return sector.vertices[size_t(wall.left)]; };
    const auto end = [&](const SceneWall &wall) { return sector.vertices[size_t(wall.right)]; };
    Fixed before = subtract(end(sector.walls.back()).z, start(sector.walls.back()).z);
    bool inside = false;
    for (const SceneWall &wall : sector.walls) {
        const Level::Vertex a = start(wall);
        const Level::Vertex b = end(wall);
        const Fixed dz = subtract(b.z, a.z);
        if (dz == 0) {
            if (z == a.z && x >= std::min(a.x, b.x) && x <= std::max(a.x, b.x))
                return true;
            continue;
        }
        if (z == a.z) {
            // Through a corner: a crossing if the walls go on the same way.
            if (x == a.x)
                return true;
            if (x < a.x && ((dz ^ before) >= 0 || before == 0))
                inside = !inside;
        } else if (z != b.z && (z > a.z) != (z > b.z)) {
            const Side side = sideOf(a, b, x, z);
            if (side == Side::kOn)
                return true;
            if (side == Side::kLeft)
                inside = !inside;
        }
        before = dz;
    }
    return inside;
}

} // namespace

bool SceneSector::has(const Level::Vertex &place) const {
    return !walls.empty() && isWithin(*this, place.x, place.z);
}

// 0x5a888
void Scene::measureWall(SceneWall &wall, const SceneSector &own) const {
    const auto pixels = [](Fixed top, Fixed bottom) { return Fixed(uint32_t(subtract(bottom, top)) * kWallPixels); };
    if (wall.next < 0) {
        wall.middleHeight = pixels(own.ceilingHeight, own.floorHeight);
        return;
    }
    const SceneSector &next = sectors[size_t(wall.next)];
    if (wall.parts & SceneWall::kHasTop)
        wall.topHeight = pixels(own.ceilingHeight, next.ceilingHeight);
    if (wall.parts & SceneWall::kHasBottom)
        wall.bottomHeight = pixels(next.floorHeight, own.floorHeight);
    if (wall.middle.texture >= 0)
        wall.middleHeight = pixels(wall.parts & SceneWall::kHasTop ? next.ceilingHeight : own.ceilingHeight,
                                   wall.parts & SceneWall::kHasBottom ? next.floorHeight : own.floorHeight);
}

Fixed SceneSector::solidFloor() const {
    return (flags[0] & Level::kSectorPit) ? add(floorHeight, kOpenDepth) : floorHeight;
}

Fixed SceneSector::solidCeiling() const {
    return (flags[0] & Level::kSectorSky) ? subtract(ceilingHeight, kOpenDepth) : ceilingHeight;
}

Fixed SceneSector::footing() const {
    const Fixed second = add(floorHeight, secondHeight);
    return secondHeight < 0 ? second : std::max(solidFloor(), second);
}

SceneSector::Gap SceneSector::gapAt(Fixed y) const {
    const Fixed second = add(floorHeight, secondHeight);
    Gap gap{second, ceilingHeight};
    if (secondHeight < 0 && subtract(y, 2 * kOne) > second)
        gap = {floorHeight, second};
    if (flags[0] & Level::kSectorPit)
        gap.floor = add(gap.floor, kOpenDepth);
    if (flags[0] & Level::kSectorSky)
        gap.ceiling = subtract(gap.ceiling, kOpenDepth);
    return gap;
}

// 0x57d3c, 0x8a10a
void Scene::measureSpan(SceneWall &wall, const SceneSector &own, bool isMoved) {
    const Level::Vertex &a = own.vertices[size_t(wall.left)];
    const Level::Vertex &b = own.vertices[size_t(wall.right)];
    const Fixed dx = subtract(b.x, a.x);
    const Fixed dz = subtract(b.z, a.z);
    wall.span = distanceOf(dx, dz);
    // The level as it's read has finer directions than those worked out in play (0x15ffd).
    const Fixed length = isMoved ? wall.span : Fixed(std::sqrt(double(dx) * dx + double(dz) * dz));
    wall.directionX = divide(dx, length);
    wall.directionZ = divide(dz, length);
    wall.angle = angleOf(dx, dz);
}

void Scene::moveWall(int sector, int wall, const Level::Vertex &to) {
    SceneSector &own = sectors[size_t(sector)];
    SceneWall &moved = own.walls[size_t(wall)];
    own.vertices[size_t(moved.left)] = to;
    measureSpan(moved, own, true);
    measureSpan(wall > 0 ? own.walls[size_t(wall) - 1] : own.walls.back(), own, true);
}

// 0x5a834, 0x5aa18
void Scene::setHeights(int sector, Fixed floor, Fixed ceiling) {
    SceneSector &own = sectors[size_t(sector)];
    own.floorHeight = floor;
    own.ceilingHeight = ceiling;
    const auto partsBetween = [](const SceneSector &from, const SceneSector &to) {
        return (from.ceilingHeight < to.ceilingHeight ? SceneWall::kHasTop : 0) |
               (from.floorHeight > to.floorHeight ? SceneWall::kHasBottom : 0);
    };
    for (SceneWall &wall : own.walls) {
        if (wall.next >= 0) {
            // A wall and its mirror are done together. In some levels the
            // mirror joins another sector, and still gets its parts from
            // this one: EXECUTOR's sector 71 and 70, say.
            const SceneSector &next = sectors[size_t(wall.next)];
            SceneWall &mirror = sectors[size_t(wall.next)].walls[size_t(wall.mirror)];
            wall.parts = partsBetween(own, next);
            mirror.parts = partsBetween(next, own);
            measureWall(mirror, next);
        }
        measureWall(wall, own);
    }
}

int Scene::sectorAt(const Vector3 &place) const {
    return smallestSector({place.x, place.z}, [&place](const SceneSector &sector) {
        return place.y >= sector.ceilingHeight && place.y <= sector.floorHeight;
    });
}

int Scene::sectorAt(const Level::Vertex &place) const {
    return smallestSector(place, [](const SceneSector &) { return true; });
}

int Scene::smallestSector(const Level::Vertex &place, const std::function<bool(const SceneSector &)> &counts) const {
    int found = -1;
    int64_t least = std::numeric_limits<int64_t>::max();
    for (size_t i = 0; i < sectors.size(); ++i) {
        const SceneSector &sector = sectors[i];
        if (!counts(sector) || sector.walls.empty())
            continue;
        const auto [west, east] = std::ranges::minmax(sector.vertices, {}, &Level::Vertex::x);
        const auto [south, north] = std::ranges::minmax(sector.vertices, {}, &Level::Vertex::z);
        if (place.x < west.x || place.x > east.x || place.z < south.z || place.z > north.z ||
            !isWithin(sector, place.x, place.z))
            continue;
        const int64_t size = (((int64_t(east.x) - west.x) >> 16) + 1) * (((int64_t(north.z) - south.z) >> 16) + 1);
        if (size < least) {
            least = size;
            found = int(i);
        }
    }
    return found;
}

// 0x59ec4
void Scene::moveObject(int object, int sector) {
    SceneObject &moved = objects[size_t(object)];
    if (moved.sector == sector)
        return;
    if (moved.sector >= 0)
        std::erase(sectors[size_t(moved.sector)].objects, object);
    if (sector >= 0) {
        std::vector<int> &list = sectors[size_t(sector)].objects;
        int spot = 0;
        while (size_t(spot) < list.size() && objects[size_t(list[size_t(spot)])].spot == spot)
            ++spot;
        list.insert(list.begin() + spot, object);
        moved.spot = spot;
    }
    moved.sector = sector;
}

int Scene::addObject(SceneObject object) {
    object.sector = -1;
    if (_freeObjects.empty()) {
        objects.push_back(std::move(object));
        return int(objects.size()) - 1;
    }
    const int place = _freeObjects.back();
    _freeObjects.pop_back();
    objects[size_t(place)] = std::move(object);
    return place;
}

void Scene::removeObject(int object) {
    moveObject(object, -1);
    objects[size_t(object)] = SceneObject();
    _freeObjects.push_back(object);
}

Look Scene::lookOf(std::string_view file) const {
    const auto look = looks.find(file);
    return look == looks.end() ? Look() : look->second;
}

// 0x8a2f4, 0x8a31c, 0x8a3dc
void Scene::dress(SceneObject &object, const Look &look) const {
    object.kind = look.kind;
    object.data = look.data;
    object.action = object.frame = 0;
    if (const SceneSprite *sprite = spriteOf(object)) {
        object.radius = sprite->radius;
        object.height = sprite->height;
    }
}

const SceneSprite *Scene::spriteOf(const SceneObject &object) const {
    if (object.kind == SceneObject::Kind::kSprite)
        return &sprites[size_t(object.data)];
    if (object.kind == SceneObject::Kind::kFrame)
        return &frames[size_t(object.data)];
    return nullptr;
}

} // namespace reluva::jedi
