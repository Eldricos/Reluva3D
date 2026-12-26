// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a level's elevators move: floors and ceilings, walls, textures and
// lights, and what stands on them or in their way.

#include "engines/jedi/world/machinery.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace reluva::jedi {

namespace {

// In the first of a wall's flags: what machines do to it.
constexpr int kWallLight = 0x8;
constexpr int kMovesWithFloor = 0x10;
constexpr int kMoves = 0x20;
constexpr int kScrollsTop = 0x40;
constexpr int kScrollsMiddle = 0x80;
constexpr int kScrollsBottom = 0x100;
constexpr int kScrollsSign = 0x200;
constexpr int kSignMovesWithFloor = 0x1000;

constexpr int kCrushes = 0x200; // in the first of a sector's

// A quarter more than what stands there takes, and that takes 1 more than its height.
constexpr Fixed kLeeway = kOne / 4;

constexpr int kWallPixels = 8;

Level::Vertex aboutCentre(const Level::Vertex &place, Fixed x, Fixed z, int angle) {
    const Fixed dx = subtract(place.x, x);
    const Fixed dz = subtract(place.z, z);
    return {add(subtract(multiply(dx, cosine(angle)), multiply(dz, sine(angle))), x),
            add(add(multiply(dx, sine(angle)), multiply(dz, cosine(angle))), z)};
}

void shift(Covering &covering, Fixed x, Fixed y) {
    covering.x = add(covering.x, x);
    covering.y = add(covering.y, y);
}

} // namespace

// 0x5cf04
Fixed Machinery::tallestIn(int sector) const {
    Fixed tallest = 0;
    for (const int object : _scene.sectors[size_t(sector)].objects)
        tallest = std::max(tallest, _scene.objects[size_t(object)].height + kOne);
    return tallest;
}

// Remains, mines that lie in wait, and items that no mission needs give way
// (0x5cf44). About half of them do: each one looked at counts against how many
// there still are, and one that stays is all that's looked at from then on.
void Machinery::crushIn(int sector) {
    const std::vector<int> &objects = _scene.sectors[size_t(sector)].objects;
    for (size_t looked = 0; looked < objects.size(); ++looked) {
        const int object = objects.front();
        const SceneObject &crushed = _scene.objects[size_t(object)];
        const bool canStay = (crushed.type & (SceneObject::kItem | SceneObject::kShot)) == 0 || crushed.lasts;
        if (canStay && !(crushed.type & SceneObject::kRemains))
            break;
        _scene.moveObject(object, -1);
    }
}

bool Machinery::secondFits(int sector, Fixed by) const {
    const SceneSector &own = _scene.sectors[size_t(sector)];
    const Fixed second = add(own.floorHeight, own.secondHeight);
    Fixed over = 0;
    Fixed under = 0;
    for (const int index : own.objects) {
        const SceneObject &object = _scene.objects[size_t(index)];
        Fixed &tallest = object.place.y <= second ? over : under;
        tallest = std::max(tallest, object.height + kOne);
    }
    const Fixed after = add(second, by);
    return subtract(own.floorHeight, add(after, kOne)) >= under && subtract(after, own.ceilingHeight) >= over;
}

// 0x365e4
void Machinery::moveHeights(Elevator &elevator, Fixed by) {
    Fixed floor = elevator.kind == Kind::kFloor || elevator.kind == Kind::kFloorAndCeiling ? by : 0;
    Fixed ceiling = elevator.kind == Kind::kCeiling || elevator.kind == Kind::kFloorAndCeiling ? by : 0;
    Fixed second = elevator.kind == Kind::kSecond ? by : 0;
    const SceneSector &own = _scene.sectors[size_t(elevator.sector)];
    const auto isTight = [&] {
        const Fixed tallest = tallestIn(elevator.sector);
        return tallest != 0 &&
               subtract(add(own.floorHeight, floor), add(own.ceilingHeight, ceiling)) < add(tallest, kLeeway);
    };
    bool isBlocked = false;
    if (second != 0 && tallestIn(elevator.sector) != 0) {
        crushIn(elevator.sector);
        isBlocked = !secondFits(elevator.sector, second);
    } else if (second == 0 && isTight()) {
        crushIn(elevator.sector);
        // Going apart is always allowed.
        isBlocked = isTight() && (floor < 0 || ceiling > 0) && !(own.flags[0] & kCrushes);
    }
    if (isBlocked) {
        skipStops(elevator, -1);
        floor = ceiling = second = 0;
    }
    const auto change = [&](int sector) {
        if (floor != 0)
            moveTextures(sector, floor);
        changeHeights(sector, floor, ceiling, second);
    };
    change(elevator.sector);
    for (const Slave &slave : elevator.slaves)
        change(slave.sector);
}

// 0x5a90c, 0x5a96c: textures stay where they are when a floor moves under them.
void Machinery::moveTextures(int sector, Fixed floor) {
    const auto move = [](SceneWall &wall, Fixed by) {
        if (wall.flags[0] & kMovesWithFloor)
            shift(wall.next >= 0 ? wall.bottom : wall.middle, 0, -by);
        if (wall.flags[0] & kSignMovesWithFloor)
            shift(wall.sign, 0, -by);
    };
    const Fixed pixels = floor * kWallPixels;
    for (SceneWall &wall : _scene.sectors[size_t(sector)].walls) {
        move(wall, pixels);
        if (wall.next >= 0)
            move(_scene.sectors[size_t(wall.next)].walls[size_t(wall.mirror)], -pixels);
    }
}

// 0x5aa18
void Machinery::changeHeights(int sector, Fixed floor, Fixed ceiling, Fixed second) {
    SceneSector &own = _scene.sectors[size_t(sector)];
    for (const int index : own.objects) {
        SceneObject &object = _scene.objects[size_t(index)];
        const auto lift = [&](Fixed from, Fixed by) {
            if (object.place.y != from)
                return;
            object.place.y = add(object.place.y, by);
            // By the floor's own way, whatever it was that took them (0x5aa7f, 0x5aa9f).
            if (object.type & SceneObject::kPlayer)
                _state.feet = add(_state.feet, floor);
        };
        // One after another: what the floor has taken to a ceiling goes on with that.
        lift(own.floorHeight, floor);
        lift(own.ceilingHeight, ceiling);
        lift(add(own.floorHeight, own.secondHeight), add(floor, second));
    }
    own.secondHeight = add(own.secondHeight, second);
    _scene.setHeights(sector, add(own.floorHeight, floor), add(own.ceilingHeight, ceiling));
}

std::vector<WallPlace> Machinery::movingWalls(int sector) const {
    std::vector<WallPlace> moving;
    const std::vector<SceneWall> &walls = _scene.sectors[size_t(sector)].walls;
    for (size_t i = 0; i < walls.size(); ++i) {
        const SceneWall &wall = walls[i];
        if (!(wall.flags[0] & kMoves))
            continue;
        moving.push_back({sector, int(i)});
        if (wall.next >= 0 && (_scene.sectors[size_t(wall.next)].walls[size_t(wall.mirror)].flags[0] & kMoves))
            moving.push_back({wall.next, wall.mirror});
    }
    return moving;
}

Machinery::Nearness Machinery::playerBy(int sector, const SceneWall &wall, const Level::Vertex &left) const {
    if (_state.object < 0)
        return {};
    const SceneObject &player = _scene.objects[size_t(_state.object)];
    const SceneSector &own = _scene.sectors[size_t(sector)];
    if (wall.next >= 0 && player.place.y <= own.floorHeight &&
        subtract(player.place.y, player.height) > own.ceilingHeight)
        return {};
    const Fixed reach = player.radius / 2 + player.radius / 4;
    const Fixed dx = subtract(player.place.x, left.x);
    const Fixed dz = subtract(player.place.z, left.z);
    const Fixed along = add(multiply(dx, wall.directionX), multiply(dz, wall.directionZ));
    if (uint32_t(add(along, reach)) > uint32_t(add(wall.span, 2 * reach)))
        return {};
    const Fixed across = subtract(multiply(dx, wall.directionZ), multiply(dz, wall.directionX));
    return {across < 0 ? -1 : 1, std::abs(across) <= reach};
}

// 0x57580, 0x5735c
bool Machinery::playerInWay(const WallPlace &place, const Level::Vertex &to, bool turns) const {
    const SceneSector &own = _scene.sectors[size_t(place.sector)];
    const SceneWall &wall = own.walls[size_t(place.wall)];
    const Nearness before = playerBy(place.sector, wall, own.vertices[size_t(wall.left)]);
    SceneWall moved = wall;
    if (turns) {
        const Level::Vertex &right = own.vertices[size_t(wall.right)];
        const Fixed dx = subtract(right.x, to.x);
        const Fixed dz = subtract(right.z, to.z);
        const Fixed length = distanceOf(dx, dz);
        moved.directionX = divide(dx, length);
        moved.directionZ = divide(dz, length);
    }
    const Nearness after = playerBy(place.sector, moved, to);
    return after.touches || before.side * after.side < 0;
}

void Machinery::placeWall(const WallPlace &wall, const Level::Vertex &to) {
    _scene.moveWall(wall.sector, wall.wall, to);
    if (_state.object >= 0 && _scene.objects[size_t(_state.object)].sector == wall.sector)
        _state.wallsMoved = true;
}

// 0x5c184
bool Machinery::slideWalls(int sector, const Elevator &elevator, Fixed by) {
    const Fixed dx = multiply(by, elevator.x);
    const Fixed dz = multiply(by, elevator.z);
    const auto slid = [&](const WallPlace &wall) {
        const SceneSector &own = _scene.sectors[size_t(wall.sector)];
        const Level::Vertex &left = own.vertices[size_t(own.walls[size_t(wall.wall)].left)];
        return Level::Vertex{add(left.x, dx), add(left.z, dz)};
    };
    const std::vector<WallPlace> walls = movingWalls(sector);
    if (std::ranges::any_of(walls, [&](const WallPlace &wall) { return playerInWay(wall, slid(wall), false); }))
        return false;
    for (const WallPlace &wall : walls)
        placeWall(wall, slid(wall));
    carry(sector, dx, dz, elevator.flags);
    return true;
}

// 0x3680c
void Machinery::moveWalls(Elevator &elevator, Fixed by) {
    _isMoving = true;
    const bool moved = slideWalls(elevator.sector, elevator, by);
    if (moved)
        for (const Slave &slave : elevator.slaves)
            slideWalls(slave.sector, elevator, by);
    _isMoving = false;
    if (!moved)
        return;
    elevator.value = add(elevator.value, by);
    takeQueued();
}

Level::Vertex Machinery::turned(const WallPlace &wall, const Elevator &elevator, int angle) const {
    const SceneWall &turning = _scene.sectors[size_t(wall.sector)].walls[size_t(wall.wall)];
    return aboutCentre(turning.home, elevator.x, elevator.z, angle);
}

// 0x5bfd8. Only a player in one of the sectors can be in the way.
bool Machinery::canTurn(int sector, const Elevator &elevator, int angle) const {
    if (_state.object < 0)
        return true;
    const std::vector<WallPlace> walls = movingWalls(sector);
    const int with = _scene.objects[size_t(_state.object)].sector;
    return std::ranges::none_of(walls, [with](const WallPlace &wall) { return wall.sector == with; }) ||
           std::ranges::none_of(
               walls, [&](const WallPlace &wall) { return playerInWay(wall, turned(wall, elevator, angle), true); });
}

// 0x368dc
void Machinery::turnWalls(Elevator &elevator, Fixed by) {
    const int change = by > 0 ? toWhole(by) : -toWhole(-by);
    const Fixed value = add(elevator.value, fromWhole(change));
    const int angle = value >> 16;
    const auto angleOf = [angle](const Slave &slave) { return angle + slave.angle; };
    if (!canTurn(elevator.sector, elevator, angle) || !std::ranges::all_of(elevator.slaves, [&](const Slave &slave) {
            return canTurn(slave.sector, elevator, angleOf(slave));
        }))
        return;
    _isMoving = true;
    const auto turn = [&](int sector, int to) {
        for (const WallPlace &wall : movingWalls(sector))
            placeWall(wall, turned(wall, elevator, to));
        carryAbout(sector, elevator, change);
    };
    turn(elevator.sector, angle);
    for (const Slave &slave : elevator.slaves)
        turn(slave.sector, angleOf(slave));
    _isMoving = false;
    elevator.value = value;
    takeQueued();
}

void Machinery::takeQueued() {
    while (!_queued.empty()) {
        const auto [elevator, call] = _queued.front();
        _queued.pop_front();
        tellElevator(elevator, call);
    }
}

void Machinery::scroll(const Elevator &elevator, int index, Fixed by) {
    SceneSector &sector = _scene.sectors[size_t(index)];
    const Fixed x = multiply(by, elevator.x);
    const Fixed z = multiply(by, elevator.z);
    switch (elevator.kind) {
    case Kind::kScrollFloor:
        shift(sector.floor, x, z);
        break;
    case Kind::kScrollCeiling:
        shift(sector.ceiling, x, z);
        break;
    case Kind::kLight:
        sector.light = add(sector.light, by);
        break;
    case Kind::kWallLight:
        for (SceneWall &wall : sector.walls)
            if (wall.flags[0] & kWallLight)
                wall.light = add(wall.light, by);
        break;
    case Kind::kScrollWalls:
        for (SceneWall &wall : sector.walls) {
            if (wall.flags[0] & kScrollsTop)
                shift(wall.top, x, z);
            if (wall.flags[0] & kScrollsMiddle)
                shift(wall.middle, x, z);
            if (wall.flags[0] & kScrollsBottom)
                shift(wall.bottom, x, z);
            if (wall.flags[0] & kScrollsSign)
                shift(wall.sign, x, z);
        }
        break;
    default:
        break;
    }
}

bool Machinery::isCarried(const SceneObject &object, const SceneSector &sector, int flags) {
    const Fixed y = object.place.y;
    return object.carried && (((flags & Elevator::kCarriesFloor) && y == sector.floorHeight) ||
                              ((flags & Elevator::kCarriesSecond) && sector.secondHeight != 0 &&
                               y == add(sector.floorHeight, sector.secondHeight)) ||
                              ((flags & Elevator::kCarriesCeiling) && y == sector.ceilingHeight));
}

// 0x5c3c4. The player goes along by themself, as on a conveyor.
void Machinery::carry(int sector, Fixed dx, Fixed dz, int flags) {
    const SceneSector &own = _scene.sectors[size_t(sector)];
    const std::vector<int> objects = own.objects;
    for (const int index : objects) {
        SceneObject &object = _scene.objects[size_t(index)];
        if (object.type == SceneObject::kPlayer || !isCarried(object, own, flags))
            continue;
        slideObject(index, dx, dz);
        const int now = _scene.sectorAt(object.place);
        if (now < 0)
            continue;
        if (now != object.sector && (object.type & (SceneObject::kItem | SceneObject::kRemains)))
            object.place.y = _scene.sectors[size_t(now)].footing();
        enterSector(index, now);
    }
}

// 0x5c29c, 0x8aa58
void Machinery::carryAbout(int sector, const Elevator &elevator, int angle) {
    const SceneSector &own = _scene.sectors[size_t(sector)];
    const std::vector<int> objects = own.objects;
    for (const int index : objects) {
        SceneObject &object = _scene.objects[size_t(index)];
        if (!isCarried(object, own, elevator.flags))
            continue;
        int &yaw = (object.type & SceneObject::kPlayer) ? _state.yaw : object.yaw;
        yaw -= angle;
        const Level::Vertex to = aboutCentre({object.place.x, object.place.z}, elevator.x, elevator.z, angle);
        slideObject(index, subtract(to.x, object.place.x), subtract(to.z, object.place.z));
        if (const int now = _scene.sectorAt(object.place); now >= 0)
            enterSector(index, now);
        if (object.kind == SceneObject::Kind::kModel)
            object.turn = rotation(object.pitch, object.yaw, object.roll);
    }
}

void Machinery::slideObject(int object, Fixed dx, Fixed dz) {
    const SceneObject &moved = _scene.objects[size_t(object)];
    Push push;
    push.object = object;
    push.by = {dx, 0, dz};
    push.room = add(moved.height, kHalf);
    push.radius = moved.radius;
    const std::optional<Obstacle> obstacle = pushObject(push);
    if (!obstacle || obstacle->wall.wall < 0)
        return;
    const Fixed along = add(multiply(dx, obstacle->directionX), multiply(dz, obstacle->directionZ));
    push.by = {multiply(along, obstacle->directionX), 0, multiply(along, obstacle->directionZ)};
    pushObject(push);
}

std::optional<Obstacle> Machinery::pushObject(const Push &push) {
    SceneObject &object = _scene.objects[size_t(push.object)];
    const Fixed before = object.place.y;
    Stand where;
    where.from = object.place;
    where.to = {add(object.place.x, push.by.x), add(object.place.z, push.by.z)};
    where.y = add(before, push.by.y);
    where.step = subtract(before, push.step);
    where.radius = push.radius;
    where.height = object.height;
    where.top = subtract(before, push.room);
    where.deepest = add(before, push.drop);
    where.room = push.room;
    where.passesObjects = _state.cheats.isStill;

    int sector = object.sector;
    std::vector<WallPlace> crossed;
    LinePath path(_scene, {where.from.x, where.from.z}, where.to);
    std::optional<Obstacle> obstacle;
    for (int i = path.next(sector); i >= 0; i = path.next(sector)) {
        const SceneWall &wall = _scene.sectors[size_t(sector)].walls[size_t(i)];
        const bool isOpen =
            Passage::isOpen(wall) && !((object.type & SceneObject::kEnemy) && (wall.flags[2] & Passage::kNotEnemies)) &&
            [&] {
                const SceneSector::Gap gap = _scene.sectors[size_t(wall.next)].gapAt(before);
                return gap.floor >= where.step && gap.floor <= where.deepest && gap.ceiling <= where.top;
            }();
        if (!isOpen) {
            const Level::Vertex &left = _scene.sectors[size_t(sector)].vertices[size_t(wall.left)];
            obstacle = Obstacle{wall.directionX, wall.directionZ, left, wall.angle, {sector, i}, -1};
            break;
        }
        crossed.push_back({sector, i});
        sector = wall.next;
    }
    bool hasRoom = true;
    if (!obstacle && push.radius != 0) {
        const Footing footing = Collision(_scene).stand(sector, where);
        hasRoom = footing.fits;
        if (!footing.fits)
            obstacle = footing.obstacle;
    }
    if (hasRoom && !obstacle) {
        enterSector(push.object, sector);
        object.place.x = where.to.x;
        object.place.z = where.to.z;
    }
    object.place.y = where.y;
    if (object.sector >= 0) {
        const SceneSector::Gap gap = _scene.sectors[size_t(object.sector)].gapAt(before);
        if (subtract(where.y, push.room) <= gap.ceiling)
            object.place.y = add(gap.ceiling, push.room);
        else
            object.place.y = std::min(where.y, gap.floor);
    }
    if (obstacle)
        return obstacle;
    for (auto wall = crossed.rbegin(); wall != crossed.rend(); ++wall) {
        tellCrossing(*wall, object.type, kCrossFront);
        // Told once more from behind, so the first one hears of twice that too (0x8a9d2).
        const SceneWall &from = _scene.sectors[size_t(wall->sector)].walls[size_t(wall->wall)];
        if (from.next >= 0)
            tellCrossing({from.next, from.mirror}, object.type, kCrossBack);
    }
    return obstacle;
}

// 0x56c4c
void Machinery::tellCrossing(const WallPlace &wall, uint32_t entity, uint32_t event) {
    const SceneWall &crossed = _scene.sectors[size_t(wall.sector)].walls[size_t(wall.wall)];
    const WallPlace behind{crossed.next, crossed.mirror};
    tellWall(wall, {MachineMessage::kTrigger, event, entity, 0, 0});
    if (behind.sector >= 0)
        tellWall(behind, {MachineMessage::kTrigger, 2 * event, entity, 0, 0});
}

} // namespace reluva::jedi
