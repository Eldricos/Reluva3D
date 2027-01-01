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

// A door's or holder's card asked for, as Actor::value has it: its place in Project::items + 1, 0 none. One the game
// doesn't make is past them all, so that no card opens it, as Check says, and its colour's gem doesn't either.
int cardAskedFor(const Project &project, const LevelObject &o) {
    const std::string name = objectProp(o, "item");
    if (name.empty())
        return 0;
    const int at = itemIndex(project, name);
    return at >= 0 ? at + 1 : int(project.items.size()) + 1;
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
        a.target = o.prop("set");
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
        // A guard is never beaten, so it's in no collection: Check names one set so.
        a.text = type != ActorType::kGuard ? o.prop("set") : std::string();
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
    } else if (type == "health" || type == "health_up") {
        // Only in a game with health; in another, Check names it.
        if (_project->health <= 0)
            return;
        item(type == "health" ? ItemKind::kHealth : ItemKind::kHealthUp, std::max(1, objectNumber(o, "amount", 1)), 7,
             13);
    } else if (type == "weapon") {
        const int kind = weaponIndex(*_project, objectProp(o, "weapon"));
        if (kind < 0)
            return;
        const Weapon &w = _project->weapons[size_t(kind)];
        item(ItemKind::kWeapon, kind, 7, 12);
        a.speed = std::max(0, objectNumber(o, "amount", w.ammo));
    } else if (type == "boost") {
        const int boost = boostByName(objectProp(o, "boost"));
        if (boost == kBoostNone || !(_project->boosts & (1 << (boost - 1))))
            return;
        item(ItemKind::kBoost, boost, 7, 14);
        a.speed = std::max(1, objectNumber(o, "seconds", 10)) * kTicksPerSecond;
    } else if (type == "item") {
        // Only one of the game's items; in another, Check names it.
        const int kind = itemIndex(*_project, objectProp(o, "item"));
        if (kind < 0)
            return;
        item(ItemKind::kCarried, kind, 7, 13);
        a.speed = std::max(1, objectNumber(o, "amount", _project->items[size_t(kind)].amount));
    } else if (type == "letter") {
        // One of no word, or past its word's end, isn't there: Check names it.
        const LevelObject *word = objectOffered(type, *_project) ? letterWord(_level, o) : nullptr;
        std::string letter = letterOf(_level, o);
        if (!word || letter.empty())
            return;
        item(ItemKind::kLetter, objectNumber(o, "index", 1) - 1, 6, 12);
        a.target = word->prop("id");
        a.text = std::move(letter);
        a.points = std::max(0, objectNumber(*word, "each"));
    } else if (type == "box") {
        if (!objectOffered(type, *_project))
            return;
        a.type = ActorType::kBox;
        const std::string open = objectProp(o, "open");
        a.kind = open == "shot"   ? kBoxByShot
                 : open == "head" ? kBoxByHead
                 : open == "pogo" ? kBoxByPogo
                 : open == "bomb" ? kBoxByBomb
                                  : kBoxByShot | kBoxByHead | kBoxByPogo | kBoxByBomb;
        a.health = std::max(1, objectNumber(o, "hits", 1));
        a.maxHealth = a.health;
        a.value = objectProp(o, "after") == "stays" ? 1 : 0;
        a.text = o.prop("set");
        _actors.push_back(std::move(a));
        // Its pickup straight after it, unseen till it's opened, so that it's counted with the level's items and
        // kept in a saved level as they are.
        const LevelObject inner = boxContents(o);
        const size_t at = _actors.size();
        if (boxCanHold(inner.type))
            spawn(inner, index, done);
        if (_actors.size() > at) {
            _actors.back().state = kItemInBox;
            _actors[at - 1].dx = 1;
        }
        return;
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
        // Nor is it in a collection, which it would keep from ever being done: Check says its Collection does nothing.
        if (t.shots == 0)
            a.text.clear();
        // Placed with few enough shots, it starts in a later phase, moving as that phase's type from the first tick.
        const EnemyType &as = enemyPhase(*_project, t, a.health);
        if (as.move == EnemyMove::kHop || as.move == EnemyMove::kWalk)
            a.timer = as.hopEvery;
        if (as.move == EnemyMove::kDrop) {
            a.y = top + a.height;
            a.homeY = a.y;
            a.state = kHanging;
        }
        if (as.shoot > 0)
            a.value = std::max(1, as.shoot * skillTuning(*_project, _skill).dartInterval / 100);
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
        a.value = cardAskedFor(*_project, o);
    } else if (type == "holder") {
        a.type = ActorType::kHolder;
        a.kind = std::max(0, keyColor(objectProp(o, "color")));
        a.on = false;
        a.value = cardAskedFor(*_project, o);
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
        a.on = type == "exit" && objectProp(o, "hidden") == "yes";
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
    } else if (type == "device") {
        if (!objectOffered(type, *_project))
            return;
        area(ActorType::kDevice);
        const std::string by = objectProp(o, "by");
        a.kind = by == "shot" ? kDeviceByShot : by == "bomb" ? kDeviceByBomb : kDeviceByShot | kDeviceByBomb;
        a.health = std::max(1, objectNumber(o, "hits", 5));
        a.maxHealth = a.health;
        a.value = objectProp(o, "touch") == "harms" ? 1 : 0;
        a.points = std::max(0, objectNumber(o, "points", 500));
        a.boss = objectProp(o, "boss") == "on";
        a.text = o.prop("set");
    } else if (type == "word") {
        // Its letters are counted once they're all placed: World's constructor.
        if (!objectOffered(type, *_project))
            return;
        a.type = ActorType::kWord;
        a.text = wordLetters(o);
        a.value = std::max(0, objectNumber(o, "bonus", 10000));
        a.kind = objectProp(o, "life") == "on" ? 1 : 0;
    } else if (type == "trigger" || type == "spawner" || type == "shake" || type == "flood" || type == "crusher" ||
               type == "scroll") {
        if (!objectOffered(type, *_project))
            return;
        if (type == "trigger") {
            area(ActorType::kTrigger);
            a.kind = objectProp(o, "repeat") == "each time" ? 1 : 0;
        } else if (type == "spawner") {
            a.type = ActorType::kSpawner;
            a.on = objectProp(o, "on") == "on";
            a.text = objectProp(o, "kind");
            a.value = objectNumber(o, "count", 5);
            a.speed = objectNumber(o, "every", 90);
            a.dy = objectNumber(o, "most", 3);
            a.homeX = objectNumber(o, "near") * kTileUnits;
        } else if (type == "shake") {
            a.type = ActorType::kShake;
            a.value = objectNumber(o, "ticks", 40);
            a.kind = objectNumber(o, "strength", 3);
        } else if (type == "flood") {
            area(ActorType::kFlood);
            a.kind = objectProp(o, "liquid") == "lava" ? 1 : 0;
            const bool full = objectProp(o, "start") == "full";
            a.homeY = full ? top : a.y;
            a.dy = full ? 1 : -1;
            a.on = objectProp(o, "on") == "on";
            a.speed = objectNumber(o, "speed", 4);
        } else if (type == "crusher") {
            area(ActorType::kCrusher);
            a.kind = objectProp(o, "cycle") == "once" ? 1 : 0;
            a.on = a.kind == 0 && objectProp(o, "on") != "off";
            a.speed = objectNumber(o, "down", 48);
            a.value = objectNumber(o, "up", 8);
            a.dx = objectNumber(o, "wait_top", 60);
            a.dy = objectNumber(o, "wait_bottom", 30);
            a.homeY = a.y;
            const int reach = objectNumber(o, "reach");
            a.homeX = reach > 0 ? a.y + reach * kTileUnits : (_level.height + 2) * kTileUnits;
            a.timer = a.dx;
        } else {
            area(ActorType::kScroll);
            Direction d;
            if (!parseDirection(objectProp(o, "dir"), d) || (d.dx != 0 && d.dy != 0) || (d.dx == 0 && d.dy == 0))
                d = {1, 0};
            a.dx = d.dx;
            a.dy = d.dy;
            a.speed = objectNumber(o, "speed", 8);
            // Begun once the players are placed, from where they are: World's constructor.
            a.on = objectProp(o, "on") == "on";
        }
    } else if (type == "crate" || type == "rope") {
        if (!objectOffered(type, *_project))
            return;
        if (type == "crate") {
            a.type = ActorType::kCrate;
            a.ground = true;
        } else {
            // Hung from the top of its tile's middle; its box takes in the whole of its swing.
            a.type = ActorType::kRope;
            a.homeX = a.x;
            a.homeY = top;
            a.height = std::clamp(objectNumber(o, "length", 5), 1, 32) * kTileUnits;
            a.halfWidth = a.height;
            a.y = top + a.height;
        }
    } else if (type == "counter") {
        // Its items are counted once they're all placed: World's constructor.
        a.type = ActorType::kCounter;
        a.text = objectProp(o, "text");
        a.kind = (objectProp(o, "count") == "on" ? 1 : 0) + (objectProp(o, "secret") == "on" ? 2 : 0);
    } else {
        return; // the start, and types the engine doesn't know (checkLevel names them)
    }
    const bool carries = a.type == ActorType::kEnemy;
    _actors.push_back(std::move(a));
    if (carries)
        attach(_project->enemies[size_t(_actors.back().kind)]);
}

Actor World::makeEnemy(int kind, int x, int y, int dir) const {
    const EnemyType &t = _project->enemies[size_t(kind)];
    Actor a;
    a.type = ActorType::kEnemy;
    a.kind = kind;
    a.x = x;
    a.y = y;
    a.dir = dir;
    a.homeX = x;
    a.homeY = y;
    a.halfWidth = t.width * kUnit / 2;
    a.height = t.height * kUnit;
    a.health = std::max(1, std::max(1, t.shots) + skillTuning(*_project, _skill).extraShots);
    a.maxHealth = a.health;
    a.points = t.shots > 0 ? t.points : 0;
    a.stomp = t.shots > 0 && t.stomp;
    a.boss = t.shots > 0 && t.boss;
    if (t.move == EnemyMove::kHop || t.move == EnemyMove::kWalk)
        a.timer = t.hopEvery;
    if (t.shoot > 0)
        a.value = std::max(1, t.shoot * skillTuning(*_project, _skill).dartInterval / 100);
    return a;
}

void World::attach(const EnemyType &type) {
    if (type.attached.empty())
        return;
    // Placed straight after it, at the level's start, and never moved from there: so it's found by how far back.
    const int at = int(_actors.size()) - 1;
    // Taken now, as the pieces added after it move the list.
    const int x = _actors.back().x;
    const int y = _actors.back().y;
    const int dir = _actors.back().dir;
    const int object = _actors.back().object;
    const int left = x - _actors.back().halfWidth;
    const int top = y - _actors.back().height;
    for (const Attachment &piece : parseAttached(type.attached)) {
        const int kind = enemyTypeIndex(*_project, piece.type);
        if (kind < 0)
            continue;
        const EnemyType &t = _project->enemies[size_t(kind)];
        // Its middle at the place as the boss faces right, its feet half its height below.
        const int across = left + piece.x * kUnit - x;
        const int feet = top + piece.y * kUnit + t.height * kUnit / 2 - y;
        Actor a = makeEnemy(kind, x + dir * across, y + feet, dir);
        a.object = object;
        a.state = kAttached;
        a.homeX = across;
        a.homeY = feet;
        a.dx = int(_actors.size()) - at;
        a.boss = false;
        _actors.push_back(std::move(a));
    }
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
    case ActorType::kExit:
        // Shown for good, as a door opened stays open.
        if (a->on) {
            a->on = false;
            sound(Sfx::kSecret);
        }
        break;
    case ActorType::kPlatform:
    case ActorType::kZapper:
    case ActorType::kLight:
    case ActorType::kDarkness:
        a->on = !a->on;
        break;
    case ActorType::kSpawner:
    case ActorType::kShake:
    case ActorType::kFlood:
    case ActorType::kCrusher:
    case ActorType::kScroll:
        workEvent(*a);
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
    if (!a || a->holds == 0 || --a->holds > 0)
        return;
    if (a->type >= ActorType::kSpawner && a->type <= ActorType::kScroll) {
        releaseEvent(*a);
        return;
    }
    if (a->on == a->heldFrom)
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
    for (const int i : _crates)
        if (const Actor &c = _actors[size_t(i)]; c.alive && c.ground && c.box().overlaps(box))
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
    // Nor over a crate.
    for (const int i : _crates)
        if (_actors[size_t(i)].alive && a->box().overlaps(_actors[size_t(i)].box()))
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
    case ActorType::kBomb:
        tickBomb(a);
        break;
    case ActorType::kBlast:
        if (--a.timer <= 0)
            a.alive = false;
        break;
    case ActorType::kItem:
        // Out of a box, it falls; the rest stay where they are.
        if (a.state == kItemFalling)
            fall(a);
        break;
    case ActorType::kBox:
    case ActorType::kDevice:
    case ActorType::kShake:
        if (a.timer > 0)
            --a.timer;
        break;
    case ActorType::kTrigger:
        tickTrigger(a);
        break;
    case ActorType::kSpawner:
        tickSpawner(index);
        break;
    case ActorType::kFlood:
        tickFlood(a);
        break;
    case ActorType::kCrusher:
        tickCrusher(a, int(index));
        break;
    case ActorType::kScroll:
        tickScroll(a);
        break;
    case ActorType::kCrate:
        tickCrate(a, int(index));
        break;
    case ActorType::kRope:
        tickRopeActor(a, int(index));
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
    const int y = a.y - a.height / 2;
    return _project->enemyWater && enemyFalls(a) &&
           (tileAt(a.x >> 8, y >> 8).kind == TileKind::kWater || liquidAt(a.x, y) == TileKind::kWater);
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

void World::tickGameEnemy(Actor &a, const EnemyType &own) {
    if (a.state == kAttached) {
        tickCarried(a, own);
        return;
    }
    // Its phase's type moves it and shoots; its own is still what's hurt.
    const EnemyType &t = enemyPhase(*_project, own, a.health);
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
    if (const auto &steps = _patterns[size_t(&t - _project->enemies.data())]; !steps.empty()) {
        tickPattern(a, t, steps);
        return;
    }
    // The player it goes for as the tick began, moving and shooting alike.
    const Player &p = target(a);
    moveAsType(a, t, p);
    if (falls)
        fall(a);
    shootAsType(a, t, p);
}

void World::moveAsType(Actor &a, const EnemyType &t, const Player &p) {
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
}

void World::shootAsType(Actor &a, const EnemyType &t, const Player &p) {
    if (t.shoot <= 0 || --a.value > 0)
        return;
    a.value = std::max(1, t.shoot * skillTuning(*_project, _skill).dartInterval / 100);
    if (t.shootRange != 0 && std::abs(p.x - a.x) > t.shootRange * kTileUnits)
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
    fireDart(a, dx, dy, t.dartSpeed, t.dartDamage);
}

void World::tickPattern(Actor &a, const EnemyType &t, const std::vector<PatternStep> &steps) {
    const bool falls =
        t.move == EnemyMove::kHop ||
        (t.gravity && (t.move == EnemyMove::kWalk || t.move == EnemyMove::kCharge || t.move == EnemyMove::kFixed));
    // A step out of range is from a pattern since changed: begin again.
    if (a.dx < 0 || size_t(a.dx) >= steps.size()) {
        a.dx = 0;
        a.dy = 0;
    }
    const Player &p = target(a);
    // Hanging from its ceiling, or on the way down or back up, a dropper drops as its move does, the pattern
    // waiting: no step begins or runs down, so none fires from the ceiling.
    if (a.state == kHanging || a.state == kDropping || a.state == kRising) {
        moveAsType(a, t, p);
        return;
    }
    const PatternStep &step = steps[size_t(a.dx)];
    if (a.dy <= 0) {
        a.dy = step.action == PatternAction::kShoot || step.action == PatternAction::kSummon ? 1 : step.amount;
        beginStep(a, t, step);
    }
    if (step.action == PatternAction::kWalk) {
        moveAsType(a, t, p);
        if (falls)
            fall(a);
        shootAsType(a, t, p);
    } else {
        // At a wall or an edge a charge stops, and waits out the step.
        if (step.action == PatternAction::kCharge && a.state == kCharging &&
            walk(a, enemySpeed(t.chargeSpeed), t.edges))
            a.state = kMoving;
        if (step.action == PatternAction::kHop && !a.ground)
            walk(a, t.speed > 0 ? enemySpeed(t.speed) : 0, false);
        if (falls || t.move == EnemyMove::kDrop)
            fall(a);
    }
    if (--a.dy > 0)
        return;
    // A dropper's charge ends where it lands: from there it climbs back, as from a drop.
    if (a.state == kCharging || (t.move == EnemyMove::kDrop && a.state == kMoving))
        a.state = t.move == EnemyMove::kDrop ? kLanded : kMoving;
    a.dx = int((size_t(a.dx) + 1) % steps.size());
}

void World::beginStep(Actor &a, const EnemyType &t, const PatternStep &step) {
    const Player &p = target(a);
    switch (step.action) {
    case PatternAction::kCharge:
        a.dir = p.x < a.x ? -1 : 1;
        a.state = kCharging;
        break;
    case PatternAction::kHop:
        if (!a.ground || t.hop <= 0)
            break;
        a.dir = p.x < a.x ? -1 : 1;
        a.vy = -enemyUp(a, t.hop + (t.hopRandom > 0 ? int(below(uint32_t(t.hopRandom))) : 0));
        a.ground = false;
        break;
    case PatternAction::kShoot:
        fireSpread(a, t, step.amount);
        break;
    case PatternAction::kSummon:
        summon(a, step.summon);
        break;
    default:
        break;
    }
}

void World::fireSpread(Actor &a, const EnemyType &t, int darts) {
    const Player &p = target(a);
    int dx = 0;
    int dy = 0;
    switch (t.aim) {
    case EnemyAim::kAhead:
        dx = a.dir;
        break;
    case EnemyAim::kPlayer:
        dx = p.x < a.x ? -1 : 1;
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
    // Fanned evenly across its way, the outermost of nine at as much again sideways: half a right angle.
    for (int i = 0; i < darts; ++i) {
        fireDart(a, dx, dy, t.dartSpeed, t.dartDamage);
        const int side = (2 * i - (darts - 1)) * t.dartSpeed / 8;
        Actor &dart = _spawned.back();
        if (dy == 0)
            dart.vy = side;
        else
            dart.vx = side;
    }
}

void World::summon(const Actor &a, const std::string &name) {
    const int kind = enemyTypeIndex(*_project, name);
    if (kind < 0)
        return;
    // The most of the type summoned alive at once, whoever summoned them: so a long fight can't fill the level.
    const EnemyType *own = gameEnemy(a);
    const int most = own ? enemyPhase(*_project, *own, a.health).summons : 1;
    const auto summoned = [&](const Actor &e) {
        return e.alive && e.type == ActorType::kEnemy && e.object < 0 && e.kind == kind && e.state != kStunned;
    };
    const int alive = int(std::count_if(_actors.begin(), _actors.end(), summoned) +
                          std::count_if(_spawned.begin(), _spawned.end(), summoned));
    if (alive >= most)
        return;
    Actor made = makeEnemy(kind, a.x, a.y, a.dir);
    // Its summoner's object + 1, or the one that summoned its summoner: what falls with it (World::beaten).
    made.holds = a.object >= 0 ? a.object + 1 : a.holds;
    add(made);
    sound(Sfx::kTeleport);
}

void World::tickCarried(Actor &a, const EnemyType &t) {
    const size_t index = size_t(&a - _actors.data());
    const Actor *boss = a.dx > 0 && size_t(a.dx) <= index ? &_actors[index - size_t(a.dx)] : nullptr;
    // Its boss beaten or gone, it falls stunned, as the boss does.
    if (!boss || !boss->alive || boss->state == kStunned) {
        a.state = kStunned;
        a.speed = 0;
        a.vy = -enemyUp(a, 24);
        a.ground = false;
        return;
    }
    a.dir = boss->dir;
    a.x = boss->x + boss->dir * a.homeX;
    a.y = boss->y + a.homeY;
    if (a.speed > 0) {
        --a.speed;
        return;
    }
    shootAsType(a, t, target(a));
}

void World::enterPhase(Actor &a, const EnemyType &t) {
    // Its pattern from its first step, its timers as the new type's from now.
    a.dx = 0;
    a.dy = 0;
    if (a.state == kCharging)
        a.state = kMoving;
    if (t.move == EnemyMove::kHop || t.move == EnemyMove::kWalk)
        a.timer = t.hopEvery;
    if (t.shoot > 0)
        a.value = std::max(1, t.shoot * skillTuning(*_project, _skill).dartInterval / 100);
    if (t.move == EnemyMove::kFly)
        a.homeY = a.y;
}

bool World::guarded(const Actor &boss) const {
    const EnemyType *own = gameEnemy(boss);
    if (!own || !own->guarded)
        return false;
    const size_t at = size_t(&boss - _actors.data());
    for (size_t i = at + 1; i < _actors.size() && i <= at + size_t(kMaxAttached); ++i) {
        const Actor &c = _actors[i];
        const EnemyType *t = gameEnemy(c);
        if (c.alive && c.state == kAttached && size_t(c.dx) == i - at && t && t->shots > 0)
            return true;
    }
    return false;
}

Actor *World::carriedHit(const Actor &boss, const Box &hit) {
    if (boss.type != ActorType::kEnemy || boss.state == kAttached)
        return nullptr;
    const size_t at = size_t(&boss - _actors.data());
    for (size_t i = at + 1; i < _actors.size() && i <= at + size_t(kMaxAttached); ++i) {
        Actor &c = _actors[i];
        if (c.alive && c.state == kAttached && size_t(c.dx) == i - at && c.box().overlaps(hit))
            return &c;
    }
    return nullptr;
}

bool World::onWeakSpot(const Actor &e, const Box &hit) const {
    const EnemyType *own = gameEnemy(e);
    if (!own || own->weakW <= 0)
        return true;
    // Measured as it faces right, mirrored as it faces left.
    const Box body = e.box();
    const int from = own->weakX * kUnit;
    const int to = (own->weakX + own->weakW) * kUnit;
    Box weak = {body.left + from, body.top + own->weakY * kUnit, body.left + to,
                body.top + (own->weakY + own->weakH) * kUnit};
    if (e.dir < 0) {
        weak.left = body.right - to;
        weak.right = body.right - from;
    }
    return weak.overlaps(hit);
}

void World::fireDart(const Actor &s, int dx, int dy, int speed, int damage) {
    // From the middle of its side, or its top or foot: for the shooter, a tile's.
    Actor dart;
    dart.type = ActorType::kDart;
    dart.value = damage > 1 ? damage : 0;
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
    const Weapon *w = a.type == ActorType::kShot && a.kind >= 0 && a.kind < int(_project->weapons.size())
                          ? &_project->weapons[size_t(a.kind)]
                          : nullptr;
    for (int i = 0; i < steps; ++i) {
        const int fromY = a.y - a.height / 2;
        a.x += a.vx / steps;
        a.y += a.vy / steps;
        const int cx = a.x;
        const int cy = a.y - a.height / 2;
        const int tx = cx >> 8;
        const int ty = cy >> 8;
        const TileInfo &info = tileAt(tx, ty);
        bool hit = (info.solid & face) != 0;
        // A ladder's top is a floor from above alone: a shot down from a player climbing in it goes on down.
        if (hit && face == side::kTop && info.kind == TileKind::kLadder && fromY >= ty * kTileUnits &&
            !(_tiles->at(_level.tile(kFrontPlane, tx, ty)).solid & side::kTop))
            hit = false;
        if (!hit && info.slope != Slope::kNone && (info.solid & side::kTop)) {
            const int px = std::clamp((cx >> 4) - tx * kTileSize, 0, kTileSize - 1);
            hit = cy >= ty * kTileUnits + slopeHeight(info.slope, px) * kUnit;
        }
        const bool wall = hit;
        // A crusher or crate stops them as a wall does, but breaks nothing behind it.
        for (const int c : _solids) {
            const Box b = _actors[size_t(c)].box();
            hit = hit || (_actors[size_t(c)].alive && cx >= b.left && cx < b.right && cy >= b.top && cy < b.bottom);
        }
        if (!hit && a.type == ActorType::kShot) {
            for (Actor &e : _actors) {
                if (!e.alive || !e.box().overlaps(a.box()))
                    continue;
                if (e.type == ActorType::kSwitch && (e.kind & kByShot)) {
                    workSwitch(e);
                    hit = true;
                } else if (e.type == ActorType::kDevice && e.on) {
                    // One that shots can't harm stops them all the same, as a wall.
                    if (e.kind & kDeviceByShot)
                        hitDevice(e, w ? w->damage : 1);
                    else
                        sound(Sfx::kBump);
                    hit = true;
                } else if (isEnemyType(e.type)) {
                    // What a boss carries is in front of it: a shot there hits that.
                    const Box shot = a.box();
                    Actor *carried = carriedHit(e, shot);
                    Actor &target = carried ? *carried : e;
                    if (w && w->pierce) {
                        // Through what it hits, each once: it goes on, and only a wall or a switch stops it.
                        const auto at = uint16_t(&target - _actors.data());
                        if (std::find(a.saved.begin(), a.saved.end(), at) == a.saved.end() &&
                            target.state != kStunned) {
                            a.saved.push_back(at);
                            hitEnemy(target, &shot, w->damage);
                        }
                        continue;
                    }
                    hit = hitEnemy(target, &shot, w ? w->damage : 1);
                }
                if (hit)
                    break;
            }
        }
        if (!hit && (a.y < 0 || a.y - a.height > _level.height * kTileUnits))
            a.alive = false;
        if (wall && a.type == ActorType::kShot && info.kind == TileKind::kBreakable)
            breakTile(tx, ty);
        if (wall && a.type == ActorType::kShot && !_blocks.empty())
            if (Actor *box = boxAt(tx, ty))
                hitBox(*box, kBoxByShot, w ? w->damage : 1);
        if (hit) {
            hitShot(a);
            return;
        }
        if (!a.alive)
            return;
    }
}

void World::tickBomb(Actor &a) {
    // Thrown, it flies on till it lands, a wall turning it back at half the speed; put down, it stays.
    if (a.vx != 0 && moveAcross(a.x, a.y, a.halfWidth, a.height, a.vx, a.ground ? a.halfWidth + kUnit : 0))
        a.vx = -a.vx / 2;
    fall(a);
    if (a.ground)
        a.vx = 0;
    if (!a.alive)
        return;
    tickTime(a.timer);
    if (--a.timer <= 0)
        blowUp(a);
}

void World::blowUp(Actor &a) {
    const ItemType &type = _project->items[size_t(a.kind)];
    a.alive = false;
    // Round its middle: what's within its reach, of the tiles their middles, of the rest the nearest of their boxes.
    const int cx = a.x;
    const int cy = a.y - a.height / 2;
    const int reach = type.radius * kTileUnits;
    const int64_t reach2 = int64_t(reach) * reach;
    const auto within = [&](const Box &b) {
        const int64_t dx = std::max({b.left - cx, 0, cx - (b.right - 1)});
        const int64_t dy = std::max({b.top - cy, 0, cy - (b.bottom - 1)});
        return dx * dx + dy * dy <= reach2;
    };
    const size_t sounds = _sounds.size();
    for (int ty = (cy - reach) >> 8; ty <= (cy + reach) >> 8; ++ty)
        for (int tx = (cx - reach) >> 8; tx <= (cx + reach) >> 8; ++tx) {
            if (!_level.inside(tx, ty) || _level.tile(kFrontPlane, tx, ty) == 0)
                continue;
            const TileKind kind = tileAt(tx, ty).kind;
            const int64_t dx = tx * kTileUnits + kTileUnits / 2 - cx;
            const int64_t dy = ty * kTileUnits + kTileUnits / 2 - cy;
            if ((kind == TileKind::kBreakable || kind == TileKind::kBlast) && dx * dx + dy * dy <= reach2)
                breakTile(tx, ty);
        }
    const Box blast = {cx - reach, cy - reach, cx + reach + 1, cy + reach + 1};
    for (Actor &e : _actors) {
        if (!e.alive || !within(e.box()))
            continue;
        if (isEnemyType(e.type))
            hitEnemy(e, &blast, type.damage);
        else if (e.type == ActorType::kSwitch && (e.kind & kByShot))
            workSwitch(e);
        else if (e.type == ActorType::kBox)
            hitBox(e, kBoxByBomb, type.damage);
        else if (e.type == ActorType::kDevice && e.on && (e.kind & kDeviceByBomb))
            hitDevice(e, type.damage);
    }
    // What it takes from a player is as from anything that moves: not while they're out of its reach.
    const int who = _who;
    for (int i = 0; i < _count && type.selfDamage > 0; ++i) {
        _who = i;
        const Player &p = me();
        if (!p.out && p.state != PlayerState::kDead && !_powers.god && boostOf(p) != kBoostInvincible &&
            p.safeTicks == 0 && within(p.box()))
            harm(type.selfDamage, cx);
    }
    _who = who;
    // Each sound once, however many tiles broke and enemies it reached.
    for (size_t i = sounds; i < _sounds.size();)
        if (std::find(_sounds.begin() + std::ptrdiff_t(sounds), _sounds.begin() + std::ptrdiff_t(i), _sounds[i]) !=
            _sounds.begin() + std::ptrdiff_t(i))
            _sounds.erase(_sounds.begin() + std::ptrdiff_t(i));
        else
            ++i;
    Actor flash;
    flash.type = ActorType::kBlast;
    flash.x = cx;
    flash.y = cy + reach;
    flash.halfWidth = reach;
    flash.height = 2 * reach;
    flash.value = reach;
    flash.timer = kBlastTicks;
    add(flash);
    sound(Sfx::kBlast);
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

bool World::hitEnemy(Actor &e, const Box *hit, int damage) {
    if (e.state == kStunned)
        return false;
    if (e.type == ActorType::kShooter)
        return true;
    if (e.type == ActorType::kGuard) {
        e.state = kPaused;
        e.timer = 40;
        return true;
    }
    const EnemyType *own = gameEnemy(e);
    // Off its weak spot, or while it carries what guards it, the hit is turned away: nothing else happens.
    if (own && own->shots > 0 && hit && (guarded(e) || !onWeakSpot(e, *hit))) {
        sound(Sfx::kBump);
        return true;
    }
    // One carried has no phases: its link to its boss is in the fields a phase begun afresh would clear.
    const bool phases = own && e.state != kAttached;
    const EnemyType *t = own ? (phases ? &enemyPhase(*_project, *own, e.health) : own) : nullptr;
    if (t && (own->shots == 0 || e.health > damage)) {
        e.speed = std::max(e.speed, t->pause);
        if (own->shots == 0)
            return true;
    }
    // A hit worth several shots is as many at once: no more than it has left.
    e.health -= std::min(damage, std::max(e.health, 1));
    if (e.health > 0) {
        sound(Sfx::kStun);
        if (phases)
            if (const EnemyType &now = enemyPhase(*_project, *own, e.health); &now != t)
                enterPhase(e, now);
        return true;
    }
    if (e.state == kAttached) {
        // Carried, it's broken off and gone, rather than stunned.
        e.alive = false;
        Actor zap;
        zap.type = ActorType::kZap;
        zap.x = e.x;
        zap.y = e.y - e.height / 2 + 4 * kUnit;
        zap.halfWidth = 4 * kUnit;
        zap.height = 8 * kUnit;
        zap.timer = kZapTicks;
        add(zap);
        sound(Sfx::kBreak);
        if (e.points > 0)
            addScore(e.points, e.x, e.y - e.height);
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
    // What it summoned that's still about falls stunned with it, as what it carries does.
    if (enemy.type == ActorType::kEnemy && enemy.object >= 0 && enemy.state != kAttached) {
        const auto fallen = [&](Actor &e) {
            if (e.alive && e.type == ActorType::kEnemy && e.object < 0 && e.state != kStunned &&
                e.holds == enemy.object + 1) {
                e.state = kStunned;
                e.speed = 0;
                e.vy = -enemyUp(e, 24);
                e.ground = false;
            }
        };
        std::for_each(_actors.begin(), _actors.end(), fallen);
        std::for_each(_spawned.begin(), _spawned.end(), fallen);
    }
    if (!enemy.text.empty())
        countSet(enemy.text, enemy.x, enemy.y - enemy.height);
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
    case ItemKind::kHealth:
        me().health = std::min(fullHealth(), me().health + a.value);
        sound(Sfx::kHealth);
        break;
    case ItemKind::kHealthUp: {
        // More for both, kept for the game; the one who took it is made whole.
        const int was = fullHealth();
        _carried.healthUps += a.value;
        const int now = fullHealth();
        _carried.healthUps -= a.value - (now - was);
        for (int i = 0; i < _count; ++i)
            if (_players[size_t(i)].health > 0)
                _players[size_t(i)].health += now - was;
        me().health = now;
        sound(Sfx::kHealth);
        break;
    }
    case ItemKind::kWeapon: {
        const int kind = std::clamp(a.value, 0, kMaxWeapons - 1);
        const bool had = (_carried.weapons >> kind) & 1;
        _carried.weapons |= 1 << kind;
        _carried.weaponAmmo[size_t(kind)] = std::min(99, _carried.weaponAmmo[size_t(kind)] + a.speed);
        // One new to the player is put in their hand.
        if (!had)
            _carried.weapon[size_t(_who)] = kind;
        sound(Sfx::kWeapon);
        break;
    }
    case ItemKind::kBoost:
        me().boost = a.value;
        me().boostTicks = a.speed;
        sound(Sfx::kBoost);
        break;
    case ItemKind::kCarried: {
        // With as many as can be carried, it's left where it is.
        const int kind = std::clamp(a.value, 0, kMaxItems - 1);
        const int most = kind < int(project.items.size()) ? project.items[size_t(kind)].max : 0;
        int &count = _carried.items[size_t(kind)];
        if (count >= most)
            return;
        count = std::min(most, count + a.speed);
        chooseItems();
        sound(Sfx::kItem);
        break;
    }
    case ItemKind::kLetter:
        if (a.points > 0)
            addScore(a.points, a.x, a.y - a.height);
        sound(Sfx::kLetter);
        break;
    }
    ++_itemsTaken;
    a.alive = false;
    if (ItemKind(a.kind) == ItemKind::kLetter)
        takeLetter(a);
    else if (!a.target.empty())
        countSet(a.target, a.x, a.y - a.height);
}

void World::takeLetter(const Actor &letter) {
    Actor *word = findById(letter.target);
    if (!word || word->type != ActorType::kWord || !word->on)
        return;
    const auto ofWord = [&](const Actor &o) {
        return o.alive && o.type == ActorType::kItem && ItemKind(o.kind) == ItemKind::kLetter &&
               o.target == letter.target;
    };
    // In order, each is the first of those left; one taken before another before it breaks the word for good.
    if (std::any_of(_actors.begin(), _actors.end(),
                    [&](const Actor &o) { return ofWord(o) && o.value < letter.value; }))
        word->state = 1;
    if (std::any_of(_actors.begin(), _actors.end(), ofWord))
        return;
    word->on = false;
    if (word->state != 0)
        return;
    sound(Sfx::kWord);
    // Above the last letter's own points.
    popup(word->text, letter.x, letter.y - letter.height - 10 * kUnit);
    if (word->value > 0)
        addScore(word->value, letter.x, letter.y - letter.height - 20 * kUnit);
    if (word->kind & 1)
        addLife();
    work(word->target);
}

std::vector<bool> World::lettersTaken(const Actor &word) const {
    const size_t letters = splitLetters(word.text).size();
    std::vector<bool> placed(letters, false);
    std::vector<bool> left(letters, false);
    for (const Actor &a : _actors)
        if (a.type == ActorType::kItem && ItemKind(a.kind) == ItemKind::kLetter && a.target == word.id &&
            a.value >= 0 && size_t(a.value) < placed.size()) {
            placed[size_t(a.value)] = true;
            left[size_t(a.value)] = left[size_t(a.value)] || a.alive;
        }
    std::vector<bool> taken(placed.size());
    for (size_t i = 0; i < taken.size(); ++i)
        taken[i] = placed[i] && !left[i];
    return taken;
}

bool World::inSet(const Actor &a, const std::string &set) const {
    // Those still to take, beat, open or destroy.
    if (!a.alive)
        return false;
    if (a.type == ActorType::kItem)
        return ItemKind(a.kind) != ItemKind::kLetter && a.target == set;
    if (isEnemyType(a.type))
        return a.state != kStunned && a.text == set;
    if (a.type == ActorType::kBox || a.type == ActorType::kDevice)
        return a.on && a.text == set;
    return false;
}

void World::countSet(const std::string &set, int x, int y) {
    Actor *c = findById(set);
    if (!c || c->type != ActorType::kCounter || !c->on)
        return;
    const int left = int(std::count_if(_actors.begin(), _actors.end(), [&](const Actor &o) { return inSet(o, set); }));
    // Above where a points item's own value rises, so the two don't cover each other.
    if (c->kind & 1)
        popup(std::to_string(c->value - left) + "/" + std::to_string(c->value), x, y - 10 * kUnit);
    if (left == 0)
        finishSet(*c, false);
}

void World::finishSet(Actor &c, bool quietly) {
    c.on = false;
    if (!quietly) {
        sound(Sfx::kSecret);
        if (!c.text.empty())
            _message = c.text;
        if (c.kind & 2)
            ++_secretsFound;
    }
    // Done before play, what it opens is open from the start, without a sound.
    const size_t sounds = _sounds.size();
    work(c.target);
    if (quietly)
        _sounds.resize(sounds);
}

void World::popup(const std::string &words, int x, int y) {
    Actor popup;
    popup.type = ActorType::kPopup;
    popup.x = x;
    popup.y = y;
    popup.text = words;
    popup.timer = kPopupTicks;
    add(popup);
}

void World::addScore(int points, int x, int y) {
    if (pointsBoosted())
        points *= 2;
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
