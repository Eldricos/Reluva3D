// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"

#include <algorithm>

namespace reluva::platformer {

namespace {

constexpr int kGravity = 4;
constexpr int kMaxFall = 72;
constexpr int kStep = 6 * kUnit;
constexpr int kDartSpeed = 48;
constexpr int kDartTicks = 600;
constexpr int kZapTicks = 10;
constexpr int kPopupTicks = 40;
// How much a fall faster than water lets slows each tick in it, as the player's does.
constexpr int kWaterDrag = 6;

// A smooth wave from -amplitude to amplitude and back over `period` ticks; whole numbers, the same everywhere.
int wave(uint64_t ticks, int period, int amplitude) {
    const int half = period / 2;
    const int p = int(ticks % uint64_t(period));
    const int q = p % half;
    // In 64 bits: a game's type's slowest, widest waves pass 2^31 before the division.
    const int v = int(int64_t(4) * q * (half - q) * amplitude / (int64_t(half) * half));
    return p < half ? v : -v;
}

// A goal item's name in a saved game: by its tile, which placing and deleting other objects doesn't change.
std::string goalName(const std::string &file, const LevelObject &o) {
    return file + "#" + std::to_string(o.x) + "," + std::to_string(o.y);
}

} // namespace

void World::spawn(const LevelObject &o, int index, const std::set<std::string> &done) {
    if (!objectAtSkill(o, _skill))
        return;
    Actor a;
    a.object = index;
    const int left = o.x * kTileUnits;
    const int top = o.y * kTileUnits;
    a.x = left + kTileUnits / 2;
    a.y = top + kTileUnits;
    a.halfWidth = kTileUnits / 2;
    a.height = kTileUnits;
    a.id = o.prop("id");
    a.target = o.prop("target");
    a.dir = objectProp(o, "dir") == "right" ? 1 : -1;
    a.health = std::max(1, objectNumber(o, "shots", 1));
    const auto area = [&](ActorType type) {
        a.type = type;
        a.areaW = std::max(1, o.w);
        a.areaH = std::max(1, o.h);
        a.halfWidth = a.areaW * kTileUnits / 2;
        a.height = a.areaH * kTileUnits;
        a.x = left + a.halfWidth;
        a.y = top + a.height;
    };
    const auto item = [&](ItemKind kind, int value, int halfWidth, int height) {
        a.type = ActorType::kItem;
        a.kind = int(kind);
        a.value = value;
        a.halfWidth = halfWidth * kUnit;
        a.height = height * kUnit;
        a.y = top + kTileUnits - 2 * kUnit;
        ++_items;
    };
    const auto enemy = [&](ActorType type, int halfWidth, int height) {
        a.type = type;
        a.halfWidth = halfWidth * kUnit;
        a.height = height * kUnit;
        a.homeX = a.x;
        a.homeY = a.y;
        // Its spec has no stomp: a level's line can't give it one.
        a.stomp = type != ActorType::kGuard && objectProp(o, "stomp") == "on";
        a.health = std::max(1, a.health + skillTuning(*_project, _skill).extraShots);
        a.maxHealth = a.health;
        a.points = std::max(0, objectNumber(o, "points"));
        a.boss = type != ActorType::kGuard && objectProp(o, "boss") == "on";
    };
    const std::string &type = o.type;
    if (type == "points") {
        item(ItemKind::kPoints, objectNumber(o, "value", 100), 6, 12);
    } else if (type == "drop") {
        item(ItemKind::kDrop, 0, 5, 10);
    } else if (type == "life") {
        item(ItemKind::kLife, 0, 7, 13);
    } else if (type == "ammo") {
        item(ItemKind::kAmmo, objectNumber(o, "amount", 5), 5, 14);
    } else if (type == "key") {
        item(ItemKind::kKey, std::max(0, keyColor(objectProp(o, "color"))), 6, 12);
    } else if (type == "goal") {
        if (_taken.count(goalName(_file, o)))
            return;
        item(ItemKind::kGoal, 0, 7, 16);
    } else if (type == "ability") {
        // One the player has already isn't there: an ability is had once in a game.
        const int bit = abilityBit(objectProp(o, "ability"));
        if (bit == 0 || can(bit))
            return;
        item(ItemKind::kAbility, bit, 7, 14);
        a.text = objectProp(o, "text");
    } else if (type == "walker") {
        enemy(ActorType::kWalker, 6, 14);
    } else if (type == "hopper") {
        enemy(ActorType::kHopper, 6, 14);
        a.timer = 30;
    } else if (type == "flyer") {
        enemy(ActorType::kFlyer, 6, 12);
    } else if (type == "charger") {
        enemy(ActorType::kCharger, 6, 16);
    } else if (type == "dropper") {
        enemy(ActorType::kDropper, 6, 12);
        a.y = top + a.height;
        a.homeY = a.y;
        a.state = kHanging;
    } else if (type == "guard") {
        enemy(ActorType::kGuard, 6, 22);
    } else if (type == "enemy") {
        const int kind = enemyTypeIndex(*_project, objectProp(o, "kind"));
        if (kind < 0)
            return; // checkGame names it
        const EnemyType &t = _project->enemies[size_t(kind)];
        a.health = std::max(1, objectNumber(o, "shots", std::max(1, t.shots)));
        enemy(ActorType::kEnemy, 0, 0);
        a.kind = kind;
        a.halfWidth = t.width * kUnit / 2;
        a.height = t.height * kUnit;
        // Unset on the object, a property is its type's; never stunned, it gives nothing for being shot.
        const std::string stomp = objectProp(o, "stomp");
        const std::string boss = objectProp(o, "boss");
        a.stomp = t.shots > 0 && (stomp.empty() ? t.stomp : stomp == "on");
        a.boss = t.shots > 0 && (boss.empty() ? t.boss : boss == "on");
        a.points = t.shots > 0 ? std::max(0, objectNumber(o, "points", t.points)) : 0;
        if (t.move == EnemyMove::kHop || t.move == EnemyMove::kWalk)
            a.timer = t.hopEvery;
        if (t.move == EnemyMove::kDrop) {
            a.y = top + a.height;
            a.homeY = a.y;
            a.state = kHanging;
        }
        if (t.shoot > 0)
            a.value = std::max(1, t.shoot * skillTuning(*_project, _skill).dartInterval / 100);
    } else if (type == "shooter") {
        a.type = ActorType::kShooter;
        Direction d;
        if (!parseDirection(objectProp(o, "dir"), d) || (d.dx == 0 && d.dy == 0) || (d.dx != 0 && d.dy != 0))
            d = {-1, 0};
        a.dx = d.dx;
        a.dy = d.dy;
        a.dir = d.dx > 0 ? 1 : -1;
        a.value = std::max(1, objectNumber(o, "interval", 120) * skillTuning(*_project, _skill).dartInterval / 100);
        a.timer = a.value;
    } else if (type == "platform" || type == "fallplat") {
        a.type = type == "platform" ? ActorType::kPlatform : ActorType::kFallPlatform;
        a.halfWidth = kTileUnits;
        a.height = kTileUnits / 2;
        a.x = left + kTileUnits;
        a.y = top + a.height;
        a.homeX = a.x;
        a.homeY = a.y;
        Direction d;
        if (parseDirection(objectProp(o, "dir"), d)) {
            a.dx = d.dx;
            a.dy = d.dy;
        }
        a.speed = objectNumber(o, "speed", 12);
        a.on = objectProp(o, "on") != "off";
    } else if (type == "arrow") {
        Direction d;
        if (_level.inside(o.x, o.y) && parseDirection(objectProp(o, "dir"), d))
            _arrows[size_t(o.y) * size_t(_level.width) + size_t(o.x)] = int8_t(1 + (d.dx + 1) + 3 * (d.dy + 1));
        return;
    } else if (type == "switch") {
        a.type = ActorType::kSwitch;
        a.on = false;
        const std::string by = objectProp(o, "by");
        a.kind = by == "shot" ? kByShot : by == "either" ? kByUp | kByShot : kByUp;
        a.value = objectNumber(o, "ticks");
    } else if (type == "plate") {
        a.type = ActorType::kPlate;
        a.halfWidth = 7 * kUnit;
        a.height = 6 * kUnit;
        a.on = false;
        a.value = objectNumber(o, "ticks");
    } else if (type == "bridge") {
        area(ActorType::kBridge);
        for (int ty = o.y; ty < o.y + a.areaH; ++ty)
            for (int tx = o.x; tx < o.x + a.areaW; ++tx)
                a.saved.push_back(_level.tile(kFrontPlane, tx, ty));
        a.on = true;
        if (objectProp(o, "on") != "on")
            setBridge(a, false);
    } else if (type == "secret") {
        area(ActorType::kSecret);
        ++_secrets;
    } else if (type == "door") {
        area(ActorType::kDoor);
        a.kind = keyColor(objectProp(o, "color"));
    } else if (type == "holder") {
        a.type = ActorType::kHolder;
        a.kind = std::max(0, keyColor(objectProp(o, "color")));
        a.on = false;
    } else if (type == "zapper") {
        area(ActorType::kZapper);
        a.value = objectNumber(o, "on_ticks", 90);
        a.speed = objectNumber(o, "off_ticks", 90);
        a.timer = objectNumber(o, "delay", 0);
        a.on = objectProp(o, "on") != "off";
    } else if (type == "checkpoint" || type == "exit") {
        a.type = type == "exit" ? ActorType::kExit : ActorType::kCheckpoint;
        a.height = 2 * kTileUnits;
        a.y = top + a.height;
        a.on = false;
    } else if (type == "sign") {
        a.type = ActorType::kSign;
        a.text = objectProp(o, "text");
    } else if (type == "entrance") {
        a.type = ActorType::kEntrance;
        a.text = objectProp(o, "level");
        a.on = !done.count(a.text);
        a.value = objectProp(o, "replay") == "yes" ? 1 : 0;
    } else if (type == "gate") {
        area(ActorType::kGate);
        a.text = objectProp(o, "level");
        if (gateOpen(o, done, _carried.goals, _carried.abilities))
            openArea(a);
    } else if (type == "teleport") {
        a.type = ActorType::kTeleport;
        if (!isMap() && objectProp(o, "by") == "touch")
            a.value = 1;
    } else if (type == "wanderer" && isMap()) {
        a.text = objectProp(o, "level");
        // One that plays a level is gone once the level is done, as an entrance is marked.
        if (!a.text.empty() && done.count(a.text))
            return;
        a.type = ActorType::kWanderer;
        a.halfWidth = 6 * kUnit;
        a.height = 10 * kUnit;
        a.homeX = a.x;
        a.homeY = a.y;
        Direction d;
        if (parseDirection(objectProp(o, "dir"), d)) {
            a.dx = d.dx;
            a.dy = d.dy;
        }
        a.dir = a.dx < 0 ? -1 : 1;
        a.speed = objectNumber(o, "speed", 8);
    } else if (type == "blocker" && isMap()) {
        if (gateOpen(o, done, _carried.goals, _carried.abilities))
            return;
        a.type = ActorType::kBlocker;
        a.text = objectProp(o, "text");
    } else if (type == "light") {
        // Only one a switch can name is in the world: the rest are drawn from the level alone, and change no play.
        if (a.id.empty())
            return;
        a.type = ActorType::kLight;
        a.on = objectProp(o, "on") != "off";
    } else if (type == "darkness") {
        a.type = ActorType::kDarkness;
        a.on = objectProp(o, "on") != "off";
    } else {
        return; // the start, and types the engine doesn't know (checkLevel names them)
    }
    _actors.push_back(std::move(a));
}

Actor *World::findById(const std::string &id) {
    if (id.empty())
        return nullptr;
    for (Actor &a : _actors)
        if (a.alive && a.id == id)
            return &a;
    return nullptr;
}

void World::work(const std::string &target) {
    Actor *a = findById(target);
    if (!a)
        return;
    switch (a->type) {
    case ActorType::kBridge:
        setBridge(*a, !a->on);
        break;
    case ActorType::kDoor:
        if (a->on)
            openArea(*a);
        break;
    case ActorType::kPlatform:
    case ActorType::kZapper:
    case ActorType::kLight:
    case ActorType::kDarkness:
        a->on = !a->on;
        break;
    default:
        break;
    }
}

void World::hold(const std::string &target) {
    Actor *a = findById(target);
    // Only the first switches it, so that two plates or timed switches on one target don't undo each other.
    if (a && a->holds++ == 0) {
        a->heldFrom = a->on;
        work(target);
    }
}

void World::release(const std::string &target) {
    Actor *a = findById(target);
    if (!a || a->holds == 0 || --a->holds > 0 || a->on == a->heldFrom)
        return;
    // Back as it was when first held, whatever a plain switch did to it meanwhile; an opened door stays open.
    if (a->type == ActorType::kBridge)
        setBridge(*a, a->heldFrom);
    else if (a->type == ActorType::kPlatform || a->type == ActorType::kZapper || a->type == ActorType::kLight ||
             a->type == ActorType::kDarkness)
        a->on = a->heldFrom;
}

void World::workSwitch(Actor &a) {
    sound(Sfx::kSwitch);
    if (a.value <= 0) {
        a.on = !a.on;
        work(a.target);
        return;
    }
    // Timed and on already, its time starts again.
    a.timer = a.value;
    if (!a.on) {
        a.on = true;
        hold(a.target);
    }
}

void World::tickSwitch(Actor &a) {
    if (a.timer <= 0)
        return;
    tickTime(a.timer);
    if (--a.timer > 0)
        return;
    if (wouldTrap(a.target)) {
        a.timer = 1;
        return;
    }
    a.on = false;
    sound(Sfx::kSwitch);
    release(a.target);
}

void World::tickPlate(Actor &a) {
    if (standsOn(a)) {
        if (!a.on) {
            a.on = true;
            a.timer = 0;
            sound(Sfx::kSwitch);
            // Pressed again before its time ran out, its target is still switched.
            if (a.state == 0) {
                a.state = 1;
                hold(a.target);
            }
        }
        return;
    }
    if (a.on) {
        a.on = false;
        a.timer = a.value;
    } else if (a.timer > 0) {
        tickTime(a.timer);
        --a.timer;
    }
    if (a.state != 0 && a.timer == 0 && !wouldTrap(a.target)) {
        a.state = 0;
        sound(Sfx::kSwitch);
        release(a.target);
    }
}

bool World::standsOn(const Actor &plate) const {
    const Box box = plate.box();
    for (int i = 0; i < _count; ++i) {
        const Player &p = _players[size_t(i)];
        if (!p.out && p.state == PlayerState::kGround && p.box().overlaps(box))
            return true;
    }
    for (const Actor &e : _actors)
        if (e.alive && e.state == kStunned && e.ground && isEnemyType(e.type) && e.box().overlaps(box))
            return true;
    return false;
}

bool World::wouldTrap(const std::string &target) {
    // A bridge switched back on doesn't bring its tiles back over the player: it waits till they're clear.
    const Actor *a = findById(target);
    if (!a || a->type != ActorType::kBridge || a->holds != 1 || !a->heldFrom || a->on)
        return false;
    for (int i = 0; i < _count; ++i)
        if (!_players[size_t(i)].out && a->box().overlaps(_players[size_t(i)].box()))
            return true;
    return false;
}

void World::tickTime(int left) {
    // Each half second, and quicker in the last.
    if (left % (left <= kTicksPerSecond ? 10 : 30) == 0)
        sound(Sfx::kTick);
}

void World::setBridge(Actor &a, bool on) {
    const Box box = a.box();
    const int left = box.left >> 8;
    const int top = box.top >> 8;
    size_t i = 0;
    for (int ty = top; ty < top + a.areaH; ++ty)
        for (int tx = left; tx < left + a.areaW; ++tx, ++i)
            _level.setTile(kFrontPlane, tx, ty, on && i < a.saved.size() ? a.saved[i] : 0);
    a.on = on;
}

void World::openArea(Actor &a) {
    const Box box = a.box();
    for (int ty = box.top >> 8; ty < (box.top >> 8) + a.areaH; ++ty)
        for (int tx = box.left >> 8; tx < (box.left >> 8) + a.areaW; ++tx)
            _level.setTile(kFrontPlane, tx, ty, 0);
    a.on = false;
    if (a.type == ActorType::kDoor)
        sound(Sfx::kDoor);
}

void World::tickActor(size_t index) {
    Actor &a = _actors[index];
    switch (a.type) {
    case ActorType::kShot:
    case ActorType::kDart:
        tickShot(a);
        break;
    case ActorType::kZap:
        if (--a.timer <= 0)
            a.alive = false;
        break;
    case ActorType::kPopup:
        a.y -= kUnit / 2;
        if (--a.timer <= 0)
            a.alive = false;
        break;
    case ActorType::kPiece:
        a.x += a.vx;
        a.y += a.vy;
        a.vy = std::min(a.vy + kGravity, kMaxFall);
        if (--a.timer <= 0)
            a.alive = false;
        break;
    case ActorType::kSecret:
        if (a.timer > 0)
            --a.timer;
        break;
    case ActorType::kPlatform:
    case ActorType::kFallPlatform:
        tickPlatform(a, int(index));
        break;
    case ActorType::kSwitch:
        tickSwitch(a);
        break;
    case ActorType::kPlate:
        tickPlate(a);
        break;
    case ActorType::kWanderer:
        tickWanderer(a);
        break;
    default:
        if (isEnemyType(a.type)) {
            tickEnemy(a);
            // Fallen out of the level before it was stunned, it's beaten all the same: else what it works never would be.
            if (!a.alive && a.state != kStunned)
                beaten(a);
        }
        break;
    }
}

bool World::walk(Actor &a, int speed, bool turnAtEdges) const {
    // Slowed as the player is, by game.ini's water walk to its walk.
    if (enemyInWater(a))
        speed = std::max(1, speed * _project->tuning.waterWalk / _project->tuning.walk);
    bool turn = moveAcross(a.x, a.y, a.halfWidth, a.height, a.dir * speed, a.ground ? a.halfWidth + kUnit : 0);
    if (!turn && turnAtEdges && a.ground) {
        const int ahead = a.x + a.dir * a.halfWidth;
        int platform = -1; // asked for, so that platforms count
        turn = floorBetween(ahead, kUnit, a.y - kStep, a.y + kStep, &platform) < 0;
    }
    if (turn)
        a.dir = -a.dir;
    return turn;
}

void World::fall(Actor &a) const {
    int platform = -1;
    if (a.ground) {
        const int floor = floorBetween(a.x, a.halfWidth, a.y - kStep, a.y + kStep, &platform);
        if (floor >= 0) {
            a.vy = 0;
            if (platform >= 0 && floor < a.y && moveUp(a.x, a.y, a.halfWidth, a.height, floor - a.y)) {
                // Lifted into a ceiling, it's left under it, off the platform, as the player is.
                a.ground = false;
                return;
            }
            a.y = floor;
            // Up and down it follows by the floor; across it's carried, as the player is. A platform later in
            // the list hasn't moved yet this tick: its last move comes to the same.
            if (platform >= 0) {
                moveAcross(a.x, a.y, a.halfWidth, a.height, _actors[size_t(platform)].vx, a.halfWidth + kUnit);
                return;
            }
            carry(a);
            // Thrown up the tick after it lands, as the player is; lying stunned, it stays.
            if (_project->enemySprings && a.state != kStunned && tileAt(a.x >> 8, a.y >> 8).kind == TileKind::kSpring) {
                a.vy = -enemyUp(a, _project->tuning.spring);
                a.ground = false;
            }
            return;
        }
        a.ground = false;
    }
    const Tuning &t = _project->tuning;
    // Going up it slows as in air, so that a hop in water, at half its speed, is lower than out of it. Sinking is
    // as the player's, but never still: at water_gravity 0 a stunned enemy would hang in the water.
    if (a.vy < 0 || !enemyInWater(a))
        a.vy = std::min(a.vy + kGravity, kMaxFall);
    else if (a.vy > t.waterFall)
        a.vy = std::max(t.waterFall, a.vy - kWaterDrag);
    else
        a.vy = std::min(a.vy + std::max(1, t.waterGravity), t.waterFall);
    if (a.vy < 0) {
        if (moveUp(a.x, a.y, a.halfWidth, a.height, a.vy))
            a.vy = 0;
    } else {
        int floor = floorBetween(a.x, a.halfWidth, a.y, a.y + a.vy, &platform);
        // Nor does a platform coming up past its feet catch it against a ceiling: it falls past it.
        int y = a.y;
        if (platform >= 0 && floor < a.y && moveUp(a.x, y, a.halfWidth, a.height, floor - a.y))
            floor = floorBetween(a.x, a.halfWidth, a.y, a.y + a.vy);
        if (floor >= 0) {
            a.y = floor;
            a.vy = 0;
            a.ground = true;
        } else {
            a.y += a.vy;
        }
    }
    if (a.y - a.height > _level.height * kTileUnits)
        a.alive = false;
}

void World::carry(Actor &a) const {
    const TileKind kind = tileAt(a.x >> 8, a.y >> 8).kind;
    if (kind == TileKind::kConveyorLeft || kind == TileKind::kConveyorRight)
        moveAcross(a.x, a.y, a.halfWidth, a.height,
                   (kind == TileKind::kConveyorLeft ? -1 : 1) * _project->tuning.conveyor, a.halfWidth + kUnit);
}

int World::enemySpeed(int speed) const {
    return std::max(1, speed * skillTuning(*_project, _skill).enemySpeed / 100);
}

bool World::enemyFalls(const Actor &a) const {
    if (a.state == kStunned)
        return true;
    switch (a.type) {
    case ActorType::kFlyer:
    case ActorType::kShooter:
        return false;
    case ActorType::kEnemy:
        if (const EnemyType *t = gameEnemy(a))
            return t->move == EnemyMove::kHop || t->move == EnemyMove::kDrop ||
                   (t->gravity && t->move != EnemyMove::kFly);
        return false;
    default:
        return isEnemyType(a.type);
    }
}

bool World::enemyInWater(const Actor &a) const {
    // By the middle of its body, as the player's.
    return _project->enemyWater && enemyFalls(a) &&
           tileAt(a.x >> 8, (a.y - a.height / 2) >> 8).kind == TileKind::kWater;
}

int World::enemyUp(const Actor &a, int speed) const {
    return enemyInWater(a) ? std::max(1, speed / 2) : speed;
}

void World::hopPart(Actor &a, int up, int upRandom, int every, int everyRandom, bool face) {
    if (--a.timer > 0)
        return;
    if (face)
        a.dir = target(a).x < a.x ? -1 : 1;
    a.vy = -enemyUp(a, up + (upRandom > 0 ? int(below(uint32_t(upRandom))) : 0));
    a.timer = every + (everyRandom > 0 ? int(below(uint32_t(everyRandom))) : 0);
    a.ground = false;
}

void World::flyPart(Actor &a, int speed, int follow, int period, int amplitude) {
    // Waves along, its middle height drifting towards a player nearby.
    const Player &p = target(a);
    if (moveAcross(a.x, a.y, a.halfWidth, a.height, a.dir * speed, 0))
        a.dir = -a.dir;
    if (std::abs(p.x - a.x) < follow * kTileUnits)
        a.homeY += p.y - kPlayerHeight / 2 > a.homeY ? 2 : -2;
    const int y = a.homeY + wave(_ticks + uint64_t(a.homeX), period, amplitude * kUnit);
    int moved = a.y;
    if (y < a.y) {
        if (moveUp(a.x, moved, a.halfWidth, a.height, y - a.y))
            a.homeY += 2;
    } else if (floorBetween(a.x, a.halfWidth, a.y, y) < 0) {
        moved = y;
    } else {
        a.homeY -= 2;
    }
    a.y = moved;
}

void World::chargePart(Actor &a, int speed, bool turnAtEdges, int sight, int chargeSpeed, int chargeTicks) {
    const Player &p = target(a);
    if (a.state == kCharging) {
        if (walk(a, chargeSpeed, turnAtEdges) || --a.timer <= 0)
            a.state = kMoving;
        return;
    }
    if (speed > 0)
        walk(a, speed, turnAtEdges);
    const int ahead = (p.x - a.x) * a.dir;
    if (p.state != PlayerState::kDead && ahead > 0 && ahead < sight * kTileUnits &&
        std::abs(p.y - a.y) < 2 * kTileUnits) {
        a.state = kCharging;
        a.timer = chargeTicks;
    }
}

void World::dropPart(Actor &a, int across, int down, int wait, int climb) {
    const Player &p = target(a);
    switch (a.state) {
    case kHanging:
        if (p.state != PlayerState::kDead && std::abs(p.x - a.x) < across * kTileUnits && p.y > a.y &&
            p.y - a.y < down * kTileUnits) {
            a.state = kDropping;
            a.ground = false;
        }
        break;
    case kDropping:
        fall(a);
        if (a.ground) {
            a.state = kLanded;
            a.timer = wait;
        }
        break;
    case kLanded:
        // On a platform, it rides it or falls off.
        fall(a);
        if (--a.timer <= 0) {
            a.state = kRising;
            a.ground = false;
        }
        break;
    case kRising:
        a.y = std::max(a.y - climb, a.homeY);
        if (a.y == a.homeY)
            a.state = kHanging;
        break;
    default:
        break;
    }
}

void World::tickEnemy(Actor &a) {
    if (a.state == kStunned) {
        fall(a);
        return;
    }
    switch (a.type) {
    case ActorType::kWalker:
        walk(a, enemySpeed(8), true);
        fall(a);
        break;
    case ActorType::kGuard:
        if (a.state == kPaused) {
            if (--a.timer <= 0)
                a.state = kMoving;
        } else {
            walk(a, enemySpeed(10), true);
        }
        fall(a);
        break;
    case ActorType::kHopper:
        if (a.ground)
            hopPart(a, 36, 16, 30, 40, true);
        else
            walk(a, enemySpeed(16), false);
        fall(a);
        break;
    case ActorType::kFlyer:
        flyPart(a, enemySpeed(10), 10, 90, 12);
        break;
    case ActorType::kCharger:
        chargePart(a, enemySpeed(8), true, 8, enemySpeed(32), 120);
        fall(a);
        break;
    case ActorType::kDropper:
        dropPart(a, 2, 10, 60, kUnit);
        break;
    case ActorType::kShooter:
        if (--a.timer <= 0) {
            a.timer = a.value;
            fireDart(a, a.dx, a.dy, kDartSpeed);
        }
        break;
    case ActorType::kEnemy:
        if (const EnemyType *type = gameEnemy(a))
            tickGameEnemy(a, *type);
        break;
    default:
        break;
    }
}

const EnemyType *World::gameEnemy(const Actor &a) const {
    const std::vector<EnemyType> &types = _project->enemies;
    return a.type == ActorType::kEnemy && a.kind >= 0 && size_t(a.kind) < types.size() ? &types[size_t(a.kind)]
                                                                                       : nullptr;
}

void World::tickGameEnemy(Actor &a, const EnemyType &t) {
    const Player &p = target(a);
    const bool falls =
        t.move == EnemyMove::kHop ||
        (t.gravity && (t.move == EnemyMove::kWalk || t.move == EnemyMove::kCharge || t.move == EnemyMove::kFixed));
    // Stopped by a shot it falls still, as the guard does, but does nothing else.
    if (a.speed > 0) {
        --a.speed;
        if (falls)
            fall(a);
        return;
    }
    const auto near = [&](int tiles) { return tiles == 0 || std::abs(p.x - a.x) <= tiles * kTileUnits; };
    const int speed = t.speed > 0 ? enemySpeed(t.speed) : 0;
    switch (t.move) {
    case EnemyMove::kWalk:
        // At a speed of 0 it would turn at every tick at an edge.
        if (speed > 0)
            walk(a, speed, t.edges);
        if (t.hop > 0 && t.gravity && a.ground && near(t.hopNear))
            hopPart(a, t.hop, t.hopRandom, t.hopEvery, t.hopEveryRandom, false);
        break;
    case EnemyMove::kHop:
        if (!a.ground)
            walk(a, speed, false);
        else if (near(t.hopNear))
            hopPart(a, t.hop, t.hopRandom, t.hopEvery, t.hopEveryRandom, true);
        break;
    case EnemyMove::kFly:
        flyPart(a, speed, t.follow, t.waveTicks, t.wave);
        break;
    case EnemyMove::kCharge:
        chargePart(a, speed, t.edges, t.sight, enemySpeed(t.chargeSpeed), t.chargeTicks);
        break;
    case EnemyMove::kDrop:
        dropPart(a, t.dropAcross, t.dropDown, t.dropWait, t.climb);
        break;
    case EnemyMove::kFixed:
        break;
    }
    if (falls)
        fall(a);
    if (t.shoot <= 0 || --a.value > 0)
        return;
    a.value = std::max(1, t.shoot * skillTuning(*_project, _skill).dartInterval / 100);
    if (!near(t.shootRange))
        return;
    int dx = 0;
    int dy = 0;
    switch (t.aim) {
    case EnemyAim::kAhead:
        dx = a.dir;
        break;
    case EnemyAim::kPlayer:
        dx = p.x < a.x ? -1 : 1;
        // One that stays put turns to it; one that moves keeps its way.
        if (t.move == EnemyMove::kFixed)
            a.dir = dx;
        break;
    case EnemyAim::kUp:
        dy = -1;
        break;
    case EnemyAim::kDown:
        dy = 1;
        break;
    }
    fireDart(a, dx, dy, t.dartSpeed);
}

void World::fireDart(const Actor &s, int dx, int dy, int speed) {
    // From the middle of its side, or its top or foot: for the shooter, a tile's.
    Actor dart;
    dart.type = ActorType::kDart;
    dart.dx = dx;
    dart.dy = dy;
    dart.vx = dx * speed;
    dart.vy = dy * speed;
    dart.dir = dx > 0 ? 1 : -1;
    dart.timer = kDartTicks;
    if (dy == 0) {
        dart.halfWidth = 4 * kUnit;
        dart.height = 4 * kUnit;
        dart.x = s.x + dx * (s.halfWidth + dart.halfWidth);
        dart.y = s.y - s.height / 2 + dart.height / 2;
    } else {
        dart.halfWidth = 2 * kUnit;
        dart.height = 8 * kUnit;
        dart.x = s.x;
        dart.y = dy < 0 ? s.y - s.height : s.y + dart.height;
    }
    add(dart);
}

void World::tickShot(Actor &a) {
    if (--a.timer <= 0) {
        a.alive = false;
        return;
    }
    // In steps under half a tile, so as not to pass through a wall or an enemy.
    const int steps = std::max(1, (std::abs(a.vx) + std::abs(a.vy) + 63) / 64);
    const uint8_t face = a.vx > 0 ? side::kLeft : a.vx < 0 ? side::kRight : a.vy > 0 ? side::kTop : side::kBottom;
    for (int i = 0; i < steps; ++i) {
        a.x += a.vx / steps;
        a.y += a.vy / steps;
        const int cx = a.x;
        const int cy = a.y - a.height / 2;
        const int tx = cx >> 8;
        const int ty = cy >> 8;
        const TileInfo &info = tileAt(tx, ty);
        bool hit = (info.solid & face) != 0;
        if (!hit && info.slope != Slope::kNone && (info.solid & side::kTop)) {
            const int px = std::clamp((cx >> 4) - tx * kTileSize, 0, kTileSize - 1);
            hit = cy >= ty * kTileUnits + slopeHeight(info.slope, px) * kUnit;
        }
        const bool wall = hit;
        if (!hit && a.type == ActorType::kShot) {
            for (Actor &e : _actors) {
                if (!e.alive || !e.box().overlaps(a.box()))
                    continue;
                if (e.type == ActorType::kSwitch && (e.kind & kByShot)) {
                    workSwitch(e);
                    hit = true;
                } else {
                    hit = isEnemyType(e.type) && hitEnemy(e);
                }
                if (hit)
                    break;
            }
        }
        if (!hit && (a.y < 0 || a.y - a.height > _level.height * kTileUnits))
            a.alive = false;
        if (wall && a.type == ActorType::kShot && info.kind == TileKind::kBreakable)
            breakTile(tx, ty);
        if (hit) {
            hitShot(a);
            return;
        }
        if (!a.alive)
            return;
    }
}

void World::breakTile(int tx, int ty) {
    const uint16_t tile = _level.tile(kFrontPlane, tx, ty);
    _level.setTile(kFrontPlane, tx, ty, 0);
    // Its four quarters thrown up and out, and falling.
    for (int q = 0; q < 4; ++q) {
        Actor piece;
        piece.type = ActorType::kPiece;
        piece.value = tile;
        piece.kind = q;
        piece.halfWidth = 4 * kUnit;
        piece.height = 8 * kUnit;
        piece.x = tx * kTileUnits + (q % 2) * (kTileUnits / 2) + piece.halfWidth;
        piece.y = ty * kTileUnits + (q / 2 + 1) * (kTileUnits / 2);
        piece.vx = (q % 2 ? 1 : -1) * (q / 2 ? 10 : 16);
        piece.vy = q / 2 ? -24 : -40;
        piece.timer = 50;
        add(piece);
    }
    sound(Sfx::kBreak);
}

void World::findSecret(Actor &a) {
    a.on = false;
    a.timer = kSecretFade;
    ++_secretsFound;
    sound(Sfx::kSecret);
    const Box box = a.box();
    const int left = box.left >> 8;
    const int top = box.top >> 8;
    a.saved.assign(size_t(kPlanes) * size_t(a.areaW) * size_t(a.areaH), 0);
    size_t i = 0;
    for (int p = 0; p < kPlanes; ++p)
        for (int ty = top; ty < top + a.areaH; ++ty)
            for (int tx = left; tx < left + a.areaW; ++tx, ++i) {
                // Only what's there to hide the way in: water, say, is drawn in front too, and stays.
                const uint16_t tile = _level.tile(Plane(p), tx, ty);
                if (tile == 0 || !_tiles->at(tile).front || _tiles->at(tile).kind != TileKind::kNone)
                    continue;
                a.saved[i] = tile;
                _level.setTile(Plane(p), tx, ty, 0);
            }
}

void World::hitShot(Actor &a) {
    Actor zap;
    zap.type = ActorType::kZap;
    zap.x = a.x;
    zap.y = a.y - a.height / 2 + 4 * kUnit;
    zap.halfWidth = 4 * kUnit;
    zap.height = 8 * kUnit;
    zap.timer = kZapTicks;
    add(zap);
    a.alive = false;
    if (a.type == ActorType::kShot)
        sound(Sfx::kShotHit);
}

bool World::hitEnemy(Actor &e) {
    if (e.state == kStunned)
        return false;
    if (e.type == ActorType::kShooter)
        return true;
    if (e.type == ActorType::kGuard) {
        e.state = kPaused;
        e.timer = 40;
        return true;
    }
    if (const EnemyType *t = gameEnemy(e); t && (t->shots == 0 || e.health > 1)) {
        e.speed = std::max(e.speed, t->pause);
        if (t->shots == 0)
            return true;
    }
    if (--e.health > 0) {
        sound(Sfx::kStun);
        return true;
    }
    e.state = kStunned;
    e.speed = 0;
    e.vy = -enemyUp(e, 24);
    e.ground = false;
    sound(Sfx::kStun);
    if (e.points > 0)
        addScore(e.points, e.x, e.y - e.height);
    beaten(e);
    return true;
}

void World::beaten(const Actor &enemy) {
    if (enemy.target.empty())
        return;
    // Enemies with one target are fought together: it's worked as the last of them is beaten.
    for (const Actor &other : _actors)
        if (&other != &enemy && other.alive && other.state != kStunned && isEnemyType(other.type) &&
            other.target == enemy.target)
            return;
    work(enemy.target);
}

void World::tickPlatform(Actor &a, int index) {
    a.vx = 0;
    a.vy = 0;
    int dx = 0;
    int dy = 0;
    const auto rides = [&](const Player &p) {
        return !p.out && p.state == PlayerState::kGround && p.platform == index;
    };
    bool ridden = false;
    for (int i = 0; i < _count; ++i)
        ridden = ridden || rides(_players[size_t(i)]);
    if (a.type == ActorType::kPlatform) {
        if (!a.on || (a.dx == 0 && a.dy == 0))
            return;
        dx = a.dx * a.speed;
        dy = a.dy * a.speed;
        // Arrows turn it when the middle of its left half reaches theirs.
        const int gx = a.x - a.halfWidth + kTileUnits / 2;
        const int gy = a.y - a.height + kTileUnits / 2;
        const int tx = (gx + dx) >> 8;
        const int ty = (gy + dy) >> 8;
        const int tile = _level.inside(tx, ty) ? ty * _level.width + tx : -1;
        // Back the other way rather than past the level's edge, on any side, or with the player standing on it,
        // their head out of its top: the view goes no higher.
        const Box box = a.box();
        const int roof = ridden ? kPlayerHeight : 0;
        const bool out = (dx < 0 && box.left + dx < 0) || (dx > 0 && box.right + dx > _level.width * kTileUnits) ||
                         (dy < 0 && box.top + dy < roof) || (dy > 0 && box.bottom + dy > _level.height * kTileUnits);
        if (out || tile < 0) {
            a.dx = -a.dx;
            a.dy = -a.dy;
            return;
        }
        if (a.state != tile + 1)
            a.state = 0;
        const int arrow = _arrows[size_t(tile)];
        if (arrow != 0 && a.state == 0) {
            const int cx = tx * kTileUnits + kTileUnits / 2;
            const int cy = ty * kTileUnits + kTileUnits / 2;
            const auto crossed = [](int from, int to, int at, int step) {
                return step == 0 || (from - at) * (to - at) <= 0;
            };
            if (crossed(gx, gx + dx, cx, dx) && crossed(gy, gy + dy, cy, dy)) {
                dx = cx - gx;
                dy = cy - gy;
                a.dx = (arrow - 1) % 3 - 1;
                a.dy = (arrow - 1) / 3 - 1;
                a.state = tile + 1;
            }
        }
    } else {
        // Sinks while stood on, through any tiles, but no lower than ground under the player's feet: it rests there
        // till they leave it, so that they aren't on it and off it in turn. Then it comes back up.
        // With two on it, the higher ground under either.
        const int top = a.y - a.height;
        int ground = -1;
        for (int i = 0; i < _count; ++i) {
            const Player &p = _players[size_t(i)];
            const bool over = !p.out && p.state == PlayerState::kGround && p.y == top &&
                              p.x + kPlayerHalfWidth > a.x - a.halfWidth && p.x - kPlayerHalfWidth < a.x + a.halfWidth;
            const int under = over ? floorBetween(p.x, kPlayerHalfWidth, top, top + kUnit) : -1;
            if (under >= 0 && (ground < 0 || under < ground))
                ground = under;
        }
        if (ground >= 0)
            dy = ground - top;
        else if (ridden && top < (_level.height + 2) * kTileUnits)
            dy = kUnit;
        else if (!ridden && a.y > a.homeY)
            dy = -std::min(kUnit / 2, a.y - a.homeY);
    }
    a.x += dx;
    a.y += dy;
    a.vx = dx;
    a.vy = dy;
    for (int i = 0; i < _count; ++i) {
        Player &p = _players[size_t(i)];
        if (rides(p))
            carryPlayer(p, a, dx);
    }
}

void World::carryPlayer(Player &p, const Actor &a, int dx) const {
    moveAcross(p.x, p.y, kPlayerHalfWidth, kPlayerHeight, dx, kPlayerHalfWidth + kUnit);
    const int top = a.y - a.height;
    if (top < p.y) {
        int y = p.y;
        if (moveUp(p.x, y, kPlayerHalfWidth, kPlayerHeight, top - p.y)) {
            p.y = y;
            p.platform = -1;
            return;
        }
    }
    p.y = top;
}

void World::collect(Actor &a) {
    const Project &project = *_project;
    switch (ItemKind(a.kind)) {
    case ItemKind::kPoints:
        addScore(a.value, a.x, a.y - a.height);
        sound(Sfx::kPoints);
        break;
    case ItemKind::kDrop:
        ++_carried.drops;
        if (project.dropsForLife > 0 && _carried.drops >= project.dropsForLife) {
            _carried.drops -= project.dropsForLife;
            addLife();
        } else {
            sound(Sfx::kDrop);
        }
        break;
    case ItemKind::kLife:
        addLife();
        break;
    case ItemKind::kAmmo:
        _carried.ammo = std::min(99, _carried.ammo + a.value);
        sound(Sfx::kAmmo);
        break;
    case ItemKind::kKey:
        ++_keys[size_t(std::clamp(a.value, 0, kKeyColors - 1))];
        sound(Sfx::kKey);
        break;
    case ItemKind::kGoal:
        ++_carried.goals;
        _taken.insert(goalName(_file, _level.objects[size_t(a.object)]));
        sound(Sfx::kGoal);
        break;
    case ItemKind::kAbility:
        _carried.abilities |= a.value & kAllAbilities;
        if (!a.text.empty())
            _message = a.text;
        sound(Sfx::kGoal);
        break;
    }
    ++_itemsTaken;
    a.alive = false;
}

void World::addScore(int points, int x, int y) {
    addPoints(points);
    Actor popup;
    popup.type = ActorType::kPopup;
    popup.x = x;
    popup.y = y;
    popup.value = points;
    popup.timer = kPopupTicks;
    add(popup);
}

void World::addPoints(int64_t points) {
    _carried.score += points;
    const int every = _project->extraLife;
    if (every > 0 && _carried.score >= _carried.nextLife) {
        // Each multiple passed is a life, the sound once.
        const int64_t lives = (_carried.score - _carried.nextLife) / every + 1;
        _carried.nextLife += lives * every;
        addLife(lives);
    }
}

void World::addLife(int64_t count) {
    _carried.lives = int(std::min<int64_t>(99, _carried.lives + count));
    sound(Sfx::kLife);
}

bool World::pathOpen(int tx, int ty) const {
    // Any side solid is a wall to a wanderer, as it is to the player walking down onto it.
    return tileAt(tx, ty).solid == 0;
}

void World::tickWanderer(Actor &a) {
    if (a.speed <= 0 || (a.dx == 0 && a.dy == 0))
        return;
    // From tile middle to tile middle, by its own middle: at each it takes an arrow's way, and turns back from a wall
    // ahead, so that it keeps to a path.
    const int gx = a.x;
    const int gy = a.y - kTileUnits / 2;
    const int tx = gx >> 8;
    const int ty = gy >> 8;
    const int dx = a.dx * a.speed;
    const int dy = a.dy * a.speed;
    const int cx = tx * kTileUnits + kTileUnits / 2;
    const int cy = ty * kTileUnits + kTileUnits / 2;
    const auto crossed = [](int from, int to, int at, int step) { return step == 0 || (from - at) * (to - at) <= 0; };
    const int tile = _level.inside(tx, ty) ? ty * _level.width + tx : -1;
    if (tile >= 0 && a.state != tile + 1 && crossed(gx, gx + dx, cx, dx) && crossed(gy, gy + dy, cy, dy)) {
        a.x = cx;
        a.y = cy + kTileUnits / 2;
        a.state = tile + 1;
        if (const int arrow = _arrows[size_t(tile)]; arrow != 0) {
            a.dx = (arrow - 1) % 3 - 1;
            a.dy = (arrow - 1) / 3 - 1;
        }
        if ((a.dx != 0 || a.dy != 0) && !pathOpen(tx + a.dx, ty + a.dy)) {
            a.dx = -a.dx;
            a.dy = -a.dy;
            // Walled in both ways, it stands.
            if (!pathOpen(tx + a.dx, ty + a.dy)) {
                a.dx = 0;
                a.dy = 0;
            }
        }
        if (a.dx != 0)
            a.dir = a.dx;
        return;
    }
    a.x += dx;
    a.y += dy;
}

} // namespace reluva::platformer
