// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/world.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/art.h"

#include <algorithm>

namespace reluva::keen::vorticons {

namespace {

constexpr int kKeenNumber = 0xff; // in a level's objects

// The view, in tiles, and how far beyond it things wake up and are left behind.
constexpr int kWakeLeft = 2;
constexpr int kWakeRight = 23;
constexpr int kWakeDown = 12;
constexpr int kLeaveLeft = 8;
constexpr int kLeaveRight = 28;
constexpr int kLeaveDown = 18;

// Where Keen is in the view as a level starts.
constexpr int32_t kStartX = 10 * kTile;
constexpr int32_t kStartY = 5 * kTile;

constexpr int kFurthestMove = 0xf00; // in a step
constexpr int kKeenFastest = 0x78;

// A tile's next picture comes every 1 << this ticks.
constexpr int kTilePace = 7;

int clampSpeed(int speed, int limit) {
    return std::clamp(speed, -limit, limit);
}

} // namespace

World::World(Game &game, int number, const LevelRules &rules)
    : _game(game), _console(game.console), _progress(game.progress), _random(game.random), _number(number),
      _rules(rules), _level(game.level(number)) {
    _view.setLevel(_level);
    _keenRight = (_level.width - 3) * kTile;
    _keenBottom = _level.height * kTile;
}

uint16_t World::tileAt(int x, int y) const {
    const size_t at = size_t(y * _level.width + x);
    return at < _level.tiles.size() ? _level.tiles[at] : uint16_t(0);
}

uint16_t World::objectAt(int x, int y) const {
    const size_t at = size_t(y * _level.width + x);
    return at < _level.objects.size() ? _level.objects[at] : uint16_t(0);
}

void World::setTile(int x, int y, uint16_t tile) {
    if (const size_t at = size_t(y * _level.width + x); at < _level.tiles.size())
        _level.tiles[at] = tile;
}

const TileInfo &World::infoAt(int x, int y) const {
    static const TileInfo kNone;
    const auto &tiles = _game.data.program.tiles();
    const size_t tile = tileAt(x, y);
    return tile < tiles.size() ? tiles[tile] : kNone;
}

int World::numberOf(Kind kind) const {
    return int(std::ranges::find(_rules.kinds, kind) - _rules.kinds.begin());
}

int World::numberOf(ThingKind kind) const {
    return int(std::ranges::find(_rules.things, kind) - _rules.things.begin());
}

uint16_t World::doorLeft(int, int) const {
    return tile::kNothing;
}

void World::placeObjects() {
    for (int y = 0; y < _level.height; ++y) {
        for (int x = 0; x < _level.width; ++x) {
            const int number = objectAt(x, y);
            if (number == kKeenNumber) {
                keen().x = x * kTile;
                keen().y = y * kTile + kTile / 2;
            } else {
                addCreature(number, x, y);
            }
        }
    }
}

// The original's loop (0x4b69).
LevelEnd World::play() {
    Object &o = addObject();
    // Only what follows is set anew (0x4b69): his first hop on the pogo stick
    // shows a picture of what he did last in the level before.
    o = _game.keen;
    _lastControls = _game.lastControls;
    o.awake = true;
    o.speedX = 0;
    o.speedY = 0;
    o.kind = Kind::kKeen;
    o.action = Action::kWalk;
    o.contact = Contact::kKeen;
    o.picture = sprite::kWalkLeft;
    // Before he's placed he's where he is on the map, and creatures look there.
    o.x = _progress.mapX;
    o.y = _progress.mapY;
    _game.god = false;
    _game.ankh = 0;
    _game.scene.setLevel(_level);
    _game.world = this;
    _console.setClock(0);
    _console.restartStep();
    placeObjects();
    viewKeen();

    _game.step();
    _console.fadeOut();
    draw();
    _console.fadeIn();
    _viewTileX = tileOf(_view.x);
    _viewTileY = tileOf(_view.y);
    while (!_game.toTitle && !_leaving && keen().kind != Kind::kNone)
        step();
    _game.world = nullptr;
    _game.keen = keen();
    _game.lastControls = _lastControls;
    if (_game.toTitle)
        return LevelEnd::kToTitle;

    _console.waitForSound();
    _console.fadeOut();
    _progress.keys = {};
    if (_leaving)
        return _leaving == 1 ? LevelEnd::kExit : _leaving == 2 ? LevelEnd::kTeleported : LevelEnd::kLitUp;
    loseFinds();
    return LevelEnd::kDied;
}

void World::step() {
    _ticks = _game.step();
    _controls = _console.controls();
    // By number, as more can come meanwhile. Each acts on a copy, so that its
    // place isn't free for them if it goes.
    for (size_t i = 0; i < _objects.size(); ++i) {
        if (_objects[i].kind == Kind::kNone)
            continue;
        Object o = _objects[i];
        if (!o.awake) {
            if (!comesIntoView(o))
                continue;
            o.awake = true;
            wake(o);
            actAndMove(o);
        } else if (i == 0 || neverSleeps(o) || !leftBehind(o)) {
            actAndMove(o);
        }
        _objects[i] = o;
    }
    scroll();

    const auto there = [](const Object &o) { return o.kind != Kind::kNone && o.awake; };
    for (size_t i = 0; i < _objects.size(); ++i) {
        if (!there(_objects[i]))
            continue;
        for (size_t j = i + 1; j < _objects.size(); ++j) {
            Object &one = _objects[i];
            Object &other = _objects[j];
            if (!there(other) || !touch(one.box, other.box))
                continue;
            meet(one, other);
            meet(other, one);
            if (_keenAlone) {
                _objects.resize(1);
                _keenAlone = false;
            }
        }
    }

    _viewTileX = tileOf(_view.x);
    _viewTileY = tileOf(_view.y);
    for (auto o = _objects.rbegin(); o != _objects.rend(); ++o)
        if (there(*o))
            _game.scene.addSprite(o->x, o->y, o->picture);
    afterSprites();
    touchTiles();
    for (size_t i = 0; i < _things.size(); ++i)
        if (_things[i].kind != ThingKind::kNone)
            actThing(_things[i]);
    draw();
    _lastControls = _controls;
    afterStep();
    if (commonKeys(_game, _number))
        _console.restartStep();
}

void World::actAndMove(Object &o) {
    setBox(o);
    o.moveX = 0;
    o.moveY = 0;
    act(o);
    o.x += o.moveX;
    o.y += o.moveY;
    setBox(o);
}

bool World::leftBehind(Object &o) const {
    const int x = tileOf(o.x);
    const int y = tileOf(o.y);
    o.y = std::max(o.y, 0);
    if (o.x < 0 || o.x > _keenRight + kTile || o.y > _keenBottom) {
        o.kind = Kind::kNone;
        return true;
    }
    if (x >= _viewTileX - kLeaveLeft && y >= _viewTileY - kLeaveLeft && x <= _viewTileX + kLeaveRight &&
        y <= _viewTileY + kLeaveDown)
        return false;
    if (numberOf(o.kind) < _rules.firstToGo)
        o.awake = false;
    else
        o.kind = Kind::kNone;
    return true;
}

bool World::comesIntoView(const Object &o) const {
    const int x = tileOf(o.x) - _viewTileX;
    const int y = tileOf(o.y) - _viewTileY;
    return x > -kWakeLeft && x < kWakeRight && y > -kWakeLeft && y < kWakeDown;
}

// With Keen, once he's far enough from its middle (0x3418).
void World::viewKeen() {
    _view.x = std::clamp(keen().x - kStartX, View::kEdge, std::max(_view.right, View::kEdge));
    _view.y = std::clamp(keen().y - kStartY, View::kEdge, std::max(_view.bottom, View::kEdge));
}

void World::placeKeen(int32_t x, int32_t y) {
    keen().x = x;
    keen().y = y;
    viewKeen();
}

void World::scroll() {
    if (keen().action != Action::kLeave && keen().action != Action::kDie)
        _view.follow(keen());
}

void World::draw() {
    _game.scene.setView(_view.x, _view.y);
    _game.scene.draw(_game.page, _console.lastStep(), kTilePace);
    _console.show(_game.page);
}

Object &World::addObject() {
    // Never Keen's.
    const auto from = _objects.begin() + (_objects.empty() ? 0 : 1);
    auto place = std::find_if(from, _objects.end(), [](const Object &o) { return o.kind == Kind::kNone; });
    if (place == _objects.end())
        place = _objects.insert(place, Object());
    *place = Object();
    place->awake = true;
    return *place;
}

Thing &World::addThing() {
    auto place = std::ranges::find(_things, ThingKind::kNone, &Thing::kind);
    if (place == _things.end())
        return _things.emplace_back();
    *place = Thing();
    return *place;
}

void World::setBox(Object &o) const {
    // Each sprite has four copies, two pixels apart. Left of the map the
    // copy's number is below 0, which finds one of the sprite before (0x2a3b).
    const int copy = (o.x >> 9) % 4;
    const auto &sprites = _game.data.graphics.sprites;
    const size_t number = size_t(copy < 0 ? o.picture - 1 : o.picture);
    if (number >= sprites.size())
        return;
    const Sprite &sprite = sprites[number];
    o.box = {o.x + sprite.left * kPixel, o.y + sprite.top * kPixel, o.x + sprite.right * kPixel,
             o.y + sprite.bottom * kPixel};
}

bool World::touch(const Box &a, const Box &b) {
    // One that has never acted has no box.
    return a.left != 0 && b.left != 0 && a.left <= b.right && a.right >= b.left && a.top <= b.bottom &&
           a.bottom >= b.top;
}

void World::act(Object &o) {
    switch (o.action) {
    case Action::kNothing:
        return;
    case Action::kWalk:
        return walk(o);
    case Action::kCrouch:
        return crouch(o);
    case Action::kAir:
        return air(o);
    case Action::kShoot:
        return shoot(o);
    case Action::kPogoAir:
        return pogoAir(o);
    case Action::kPogoGround:
        return pogoGround(o);
    case Action::kFrozen:
        return frozen(o);
    case Action::kLeave:
        return leave(o);
    case Action::kDie:
        return die(o);
    case Action::kFly:
        return flyShot(o);
    case Action::kBurst:
        o.kind = Kind::kSpent;
        o.time = int16_t(o.time + _ticks);
        if (o.time > 20)
            o.kind = Kind::kNone;
        return;
    case Action::kFall:
        o.kind = Kind::kSpent;
        o.time = int16_t(o.time + _ticks);
        if (constexpr int kPictureTicks = 40; o.time > kPictureTicks) {
            o.time = int16_t(o.time - kPictureTicks);
            ++o.picture;
            if (--o.own == 1)
                o.action = Action::kLie;
        }
        o.speedX = 0;
        fall(o);
        move(o);
        return;
    case Action::kLie:
        ++o.time;
        fall(o);
        move(o);
        return;
    case Action::kVanish:
        o.kind = Kind::kNone;
        return;
    default:
        return actOwn(o);
    }
}

void World::meet(Object &o, Object &other) {
    switch (o.contact) {
    case Contact::kNothing:
        return;
    case Contact::kKeen:
        return keenMeets(o, other);
    case Contact::kShot:
    case Contact::kEnemyShot:
        return shotMeets(o, other);
    default:
        return meetOwn(o, other);
    }
}

void World::actThing(Thing &thing) {
    switch (thing.action) {
    case ThingAction::kNothing:
        return;
    case ThingAction::kOpen:
        return slideDoor(thing);
    case ThingAction::kExtend:
        return extendBridge(thing);
    case ThingAction::kWithdraw:
        return withdrawBridge(thing);
    case ThingAction::kFlash:
        return flashBorder(thing);
    default:
        return actOwnThing(thing);
    }
}

void World::flashBorder(Thing &thing) {
    constexpr int kLasts = 300;
    constexpr int kEachColor = 64; // ticks
    thing.time = int16_t(thing.time + _ticks);
    const bool over = thing.time > kLasts;
    if (over)
        thing.kind = ThingKind::kNone;
    _console.setBorderLit(!over && (_console.clock() / kEachColor) % 2 == 1);
}

void World::fall(Object &o) const {
    constexpr int kGravity = 3;
    constexpr int kFastest = 200;
    constexpr int kFastestUp = -400;
    for (int tick = 1; tick <= _ticks; ++tick) {
        o.speedY = int16_t(std::clamp(o.speedY + kGravity, kFastestUp, kFastest));
        // move() adds the whole of the last speed.
        if (tick != _ticks)
            o.moveY = int16_t(o.moveY + o.speedY);
    }
}

void World::fallBy(Object &o, int limit, int change) const {
    for (int tick = 1; tick <= _ticks; ++tick) {
        o.speedY = int16_t(clampSpeed(o.speedY + change, limit));
        if (tick != _ticks)
            o.moveY = int16_t(o.moveY + o.speedY);
    }
}

void World::accelerate(Object &o, int change) const {
    for (int tick = 1; tick <= _ticks; ++tick) {
        o.speedX = int16_t(clampSpeed(o.speedX + change, kKeenFastest));
        if (tick != _ticks)
            o.moveX = int16_t(o.moveX + o.speedX);
    }
}

// (0x2c97)
unsigned World::move(Object &o) const {
    o.moveX = int16_t(o.moveX + o.speedX * _ticks);
    o.moveY = int16_t(o.moveY + o.speedY * _ticks);
    return stopAtWalls(o);
}

unsigned World::stopAtWalls(Object &o) const {
    o.moveX = int16_t(clampSpeed(o.moveX, kFurthestMove));
    o.moveY = int16_t(clampSpeed(o.moveY, kFurthestMove));
    return moveToWall(o, [&](int x, int y, Side side) {
        const TileInfo &tile = infoAt(x, y);
        return (side == kBottomSide  ? tile.top
                : side == kTopSide   ? tile.bottom
                : side == kRightSide ? tile.left
                                     : tile.right) != 0;
    });
}

} // namespace reluva::keen::vorticons
