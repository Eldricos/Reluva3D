// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/reach.h"

#include "engines/jedi/world/collision.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace reluva::jedi {

namespace {

// Of an opening one can be heard or seen through.
constexpr Fixed kLeastOpening = kHalf;

bool isInBox(const Vector3 &place, const Surroundings &about) {
    return std::abs(subtract(place.x, about.place.x)) <= about.radius &&
           std::abs(subtract(place.y, about.place.y)) <= about.radius &&
           std::abs(subtract(place.z, about.place.z)) <= about.radius;
}

bool touchesBox(const SceneSector &sector, const Surroundings &about) {
    if (sector.objects.empty() || sector.vertices.empty())
        return false;
    const auto [west, east] = std::ranges::minmax(sector.vertices, {}, &Level::Vertex::x);
    const auto [south, north] = std::ranges::minmax(sector.vertices, {}, &Level::Vertex::z);
    const Vector3 &place = about.place;
    if (subtract(place.x, about.radius) > east.x || add(place.x, about.radius) < west.x ||
        subtract(place.z, about.radius) > north.z || add(place.z, about.radius) < south.z)
        return false;
    const SceneSector::Gap gap = sector.gapAt(place.y);
    return gap.floor >= subtract(place.y, about.radius) && gap.ceiling <= add(place.y, about.radius);
}

bool isOpenTo(const Scene &scene, const Surroundings &about, const SceneObject &object) {
    LinePath path(scene, {about.place.x, about.place.z}, {object.place.x, object.place.z});
    int sector = about.sector;
    while (sector != object.sector) {
        const int wall = path.next(sector);
        if (wall < 0)
            return false;
        sector = scene.sectors[size_t(sector)].walls[size_t(wall)].next;
        if (sector < 0)
            return false;
        const SceneSector &entered = scene.sectors[size_t(sector)];
        if (subtract(entered.floorHeight, entered.ceilingHeight) < kLeastOpening)
            break;
    }
    return sector == object.sector;
}

template<typename IsReached>
std::vector<int> objectsNear(const Scene &scene, const Surroundings &about, uint32_t types, int but,
                             IsReached isReached) {
    std::vector<int> found;
    for (const SceneSector &sector : scene.sectors) {
        if (!touchesBox(sector, about))
            continue;
        for (const int i : sector.objects) {
            const SceneObject &object = scene.objects[size_t(i)];
            if (i != but && (object.type & types) && isInBox(object.place, about) && isReached(object))
                found.push_back(i);
        }
    }
    return found;
}

} // namespace

std::vector<int> objectsInReach(const Scene &scene, const Surroundings &about, uint32_t types, int but) {
    return objectsNear(scene, about, types, but,
                       [&](const SceneObject &object) { return isOpenTo(scene, about, object); });
}

std::vector<int> objectsInLine(const Scene &scene, const Surroundings &about, uint32_t types, int but) {
    constexpr int kStopsShots = 8;
    return objectsNear(scene, about, types, but, [&](const SceneObject &object) {
        const SightEnd from{about.sector, about.place};
        SightEnd to{object.sector, object.place};
        if (lookAlong(scene, from, to, kStopsShots) == Sight::kClear)
            return true;
        to.place.y = subtract(to.place.y, object.height);
        return lookAlong(scene, from, to, kStopsShots) == Sight::kClear;
    });
}

Sight lookAlong(const Scene &scene, const SightEnd &from, const SightEnd &to, int stops) {
    const Fixed length = roughDistance(subtract(from.place.x, to.place.x), subtract(from.place.z, to.place.z));
    const Fixed slope = divide(subtract(to.place.y, from.place.y), length);
    LinePath path(scene, {from.place.x, from.place.z}, {to.place.x, to.place.z});
    int sector = from.sector;
    for (int i = path.next(sector); i >= 0; i = path.next(sector)) {
        const SceneSector &own = scene.sectors[size_t(sector)];
        const SceneWall &wall = own.walls[size_t(i)];
        if (wall.next < 0)
            return Sight::kWalled;
        if (wall.flags[2] & stops)
            return Sight::kHidden;
        const Fixed y = add(from.place.y, multiply(path.distance(), slope));
        const SceneSector &next = scene.sectors[size_t(wall.next)];
        if (y < std::max(own.ceilingHeight, next.ceilingHeight) || y > std::min(own.floorHeight, next.floorHeight))
            return Sight::kHidden;
        sector = wall.next;
    }
    return sector == to.sector ? Sight::kClear : Sight::kHidden;
}

bool canSee(const Scene &scene, const SceneObject &from, const SceneObject &to) {
    const SightEnd eyes{from.sector, {from.place.x, subtract(from.place.y, from.height), from.place.z}};
    SightEnd seen{to.sector, to.place};
    const Sight feet = lookAlong(scene, eyes, seen, 0);
    if (feet != Sight::kHidden)
        return feet == Sight::kClear;
    seen.place.y = subtract(seen.place.y, to.height);
    return lookAlong(scene, eyes, seen, 0) == Sight::kClear;
}

} // namespace reluva::jedi
