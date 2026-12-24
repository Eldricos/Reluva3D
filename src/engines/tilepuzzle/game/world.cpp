// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/world.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::tilepuzzle {

namespace {

// Steps of FNV-1a, a whole value at a time.
uint64_t mixed(uint64_t h, uint64_t v) {
    h = (h ^ v) * 0x100000001b3ull;
    return h ^ (h >> 29);
}

} // namespace

World::World(const Level &level)
    : _width(level.width()), _height(level.height()), _ground(size_t(_width) * size_t(_height)),
      _colors(_ground.size()), _items(_ground.size()), _occupants(_ground.size()), _gemsLeft(level.gemsToOpen()),
      _limit(level.timeLimit * kTicksPerSecond) {
    _player.kind = ThingKind::kPlayer;
    _player.facing = Direction::kDown;
    for (int y = 0; y < _height; ++y)
        for (int x = 0; x < _width; ++x) {
            const size_t i = index(x, y);
            _ground[i] = level.ground(x, y);
            _colors[i] = uint8_t(level.linkColor(x, y));
            if (_ground[i] == Ground::kPlate)
                _plates.push_back(i);
            const Thing t = level.thing(x, y);
            Mover m;
            m.kind = t.kind;
            m.facing = t.facing;
            m.x = m.fromX = int16_t(x);
            m.y = m.fromY = int16_t(y);
            if (t.kind == ThingKind::kPlayer) {
                m.facing = Direction::kDown;
                _player = m;
            } else if (isItem(t.kind)) {
                _items[i] = t.kind;
            } else if (t.kind != ThingKind::kNone) {
                _movers.push_back(m);
                _occupants[i] = uint16_t(_movers.size());
            }
        }
    updateGates();
    _happened = 0;
}

Mover *World::occupant(int x, int y) {
    const uint16_t i = _occupants[index(x, y)];
    return i ? &_movers[size_t(i - 1)] : nullptr;
}

const Mover *World::occupant(int x, int y) const {
    const uint16_t i = _occupants[index(x, y)];
    return i ? &_movers[size_t(i - 1)] : nullptr;
}

bool World::pressed(int x, int y) const {
    if (playerAt(x, y) && _player.left == 0)
        return true;
    const Mover *m = occupant(x, y);
    return m && m->left == 0;
}

// Where the ground under it takes the player or a boulder.
Direction World::carried(const Mover &mover) const {
    const Ground g = ground(mover.x, mover.y);
    return g == Ground::kIce ? mover.facing : rollerDirection(g);
}

bool World::boulderCanGo(const Mover &boulder, Direction d) const {
    const int x = boulder.x + stepX(d);
    const int y = boulder.y + stepY(d);
    if (!inside(x, y) || playerAt(x, y) || occupant(x, y) || item(x, y) != ThingKind::kNone)
        return false;
    const Ground g = ground(x, y);
    if (g == Ground::kGateShut || g == Ground::kGateOpen)
        return gateOpen(x, y);
    return !isWall(g) && doorColor(g) < 0 && g != Ground::kSign && g != Ground::kExit;
}

bool World::playerCanGo(Direction d) const {
    const int x = _player.x + stepX(d);
    const int y = _player.y + stepY(d);
    if (!inside(x, y))
        return false;
    const Ground g = ground(x, y);
    if (isWall(g) || (g == Ground::kExit && !exitOpen()))
        return false;
    if ((g == Ground::kGateShut || g == Ground::kGateOpen) && !gateOpen(x, y))
        return false;
    if (const int color = doorColor(g); color >= 0 && keys(color) == 0)
        return false;
    const Mover *m = occupant(x, y);
    if (m && m->kind == ThingKind::kBoulder)
        return m->left == 0 && boulderCanGo(*m, d);
    return true; // a creature doesn't stop the player: walking into it is their mistake
}

bool World::creatureCanGo(const Mover &creature, Direction d) const {
    const int x = creature.x + stepX(d);
    const int y = creature.y + stepY(d);
    if (!inside(x, y) || occupant(x, y) || item(x, y) != ThingKind::kNone)
        return false;
    switch (ground(x, y)) {
    case Ground::kFloor:
    case Ground::kFlagstones:
    case Ground::kSteppingStone:
    case Ground::kSwitch:
    case Ground::kPlate:
        return true;
    case Ground::kGateShut:
    case Ground::kGateOpen:
        return gateOpen(x, y);
    default:
        return false;
    }
}

bool World::venomPasses(int x, int y) const {
    if (!inside(x, y) || occupant(x, y))
        return false;
    const Ground g = ground(x, y);
    if (g == Ground::kGateShut || g == Ground::kGateOpen)
        return gateOpen(x, y);
    return !isWall(g) && doorColor(g) < 0 && g != Ground::kSign && g != Ground::kExit;
}

bool World::ready() const {
    if (_status != Status::kPlaying || _player.left > 0)
        return false;
    const Direction d = carried(_player);
    return d == Direction::kNone || !playerCanGo(d);
}

void World::setOff(Mover &mover, Direction d, int ticks) {
    mover.facing = d;
    mover.fromX = mover.x;
    mover.fromY = mover.y;
    mover.x = int16_t(mover.x + stepX(d));
    mover.y = int16_t(mover.y + stepY(d));
    mover.left = mover.total = uint8_t(ticks);
    if (mover.kind == ThingKind::kNone || mover.kind == ThingKind::kPlayer)
        return;
    std::swap(_occupants[index(mover.fromX, mover.fromY)], _occupants[index(mover.x, mover.y)]);
}

void World::die(Death death) {
    if (_status != Status::kPlaying)
        return;
    _status = Status::kDied;
    _death = death;
    _happened |= happening::kDied;
}

void World::tick(Direction held) {
    _happened = 0;
    if (_status != Status::kPlaying)
        return;
    ++_ticks;
    movePlayer(held);
    for (size_t i = 0; i < _movers.size() && _status == Status::kPlaying; ++i) {
        Mover &m = _movers[i];
        if (m.gone)
            continue;
        if (m.kind == ThingKind::kBoulder)
            moveBoulder(m);
        else if (m.kind == ThingKind::kSnake)
            watch(m);
        else
            moveCreature(m);
    }
    if (_status == Status::kPlaying)
        moveVenom();
    updateGates();
    if (_limit > 0 && _ticks >= _limit)
        die(Death::kTime);
}

void World::movePlayer(Direction held) {
    if (_player.left == 0) {
        const Direction d = carried(_player);
        if (d != Direction::kNone && playerCanGo(d)) {
            playerGoes(d, kSlideTicks);
        } else if (held != Direction::kNone) {
            _player.facing = held;
            if (playerCanGo(held))
                playerGoes(held, kWalkTicks);
        }
    }
    if (_status == Status::kPlaying && _player.left > 0 && --_player.left == 0)
        playerArrives();
}

void World::playerGoes(Direction d, int ticks) {
    const int x = _player.x + stepX(d);
    const int y = _player.y + stepY(d);
    if (Mover *m = occupant(x, y); m && m->kind == ThingKind::kBoulder) {
        setOff(*m, d, ticks);
        _happened |= happening::kPush;
    }
    if (const int color = doorColor(ground(x, y)); color >= 0) {
        --_keys[size_t(color)];
        _ground[index(x, y)] = Ground::kFloor;
        _happened |= happening::kDoor;
    }
    setOff(_player, d, ticks);
    // Caught now, not once both have moved: they'd pass through each other.
    if (occupant(x, y))
        die(Death::kCaught);
    for (const Mover &v : _venom)
        if (v.x == x && v.y == y)
            die(Death::kVenom);
}

void World::playerArrives() {
    const size_t i = index(_player.x, _player.y);
    if (_items[i] == ThingKind::kGem) {
        _happened |= happening::kGem;
        if (--_gemsLeft == 0)
            _happened |= happening::kExitOpened;
    } else if (const int color = keyColor(_items[i]); color >= 0) {
        ++_keys[size_t(color)];
        _happened |= happening::kKey;
    }
    _items[i] = ThingKind::kNone;
    if (_ground[i] == Ground::kWater) {
        _happened |= happening::kSplash;
        die(Death::kDrowned);
    } else if (_ground[i] == Ground::kSwitch) {
        toggle(i);
    } else if (_ground[i] == Ground::kExit) {
        _status = Status::kWon;
        _happened |= happening::kWon;
    }
}

void World::moveBoulder(Mover &boulder) {
    if (boulder.left == 0) {
        const Direction d = carried(boulder);
        if (d == Direction::kNone)
            return;
        if (!boulderCanGo(boulder, d)) {
            boulder.facing = Direction::kNone; // on ice, it has come to rest
            return;
        }
        setOff(boulder, d, kSlideTicks);
    }
    if (--boulder.left > 0)
        return;
    const size_t i = index(boulder.x, boulder.y);
    if (_ground[i] == Ground::kWater) {
        _ground[i] = Ground::kSteppingStone;
        _occupants[i] = 0;
        boulder.gone = true;
        _happened |= happening::kSplash;
    } else if (_ground[i] == Ground::kSwitch) {
        toggle(i);
    }
    if (_ground[i] != Ground::kIce)
        boulder.facing = Direction::kNone;
}

void World::moveCreature(Mover &creature) {
    if (creature.left == 0) {
        std::array<Direction, 4> tries{Direction::kNone, Direction::kNone, Direction::kNone, Direction::kNone};
        int ticks = kSpiderTicks;
        const Direction f = creature.facing;
        if (creature.kind == ThingKind::kSpider) {
            tries = {turned(f, 3), f, turned(f, 1), turned(f, 2)};
        } else if (creature.kind == ThingKind::kScorpion) {
            tries = {turned(f, 1), f, turned(f, 3), turned(f, 2)};
        } else if (creature.kind == ThingKind::kBeetle) {
            ticks = kBeetleTicks;
            tries = {f, turned(f, 2), Direction::kNone, Direction::kNone};
        } else {
            ticks = kMummyTicks;
            const int dx = _player.x - creature.x;
            const int dy = _player.y - creature.y;
            const Direction across = dx > 0 ? Direction::kRight : dx < 0 ? Direction::kLeft : Direction::kNone;
            const Direction down = dy > 0 ? Direction::kDown : dy < 0 ? Direction::kUp : Direction::kNone;
            tries[0] = std::abs(dx) > std::abs(dy) ? across : down;
            tries[1] = std::abs(dx) > std::abs(dy) ? down : across;
        }
        const auto way = std::find_if(tries.begin(), tries.end(),
                                      [&](Direction d) { return d != Direction::kNone && creatureCanGo(creature, d); });
        if (way == tries.end())
            return;
        setOff(creature, *way, ticks);
        if (playerAt(creature.x, creature.y))
            die(Death::kCaught);
    }
    if (--creature.left == 0 && ground(creature.x, creature.y) == Ground::kSwitch)
        toggle(index(creature.x, creature.y));
}

void World::watch(Mover &snake) {
    if (snake.rest > 0) {
        --snake.rest;
        return;
    }
    const int dx = stepX(snake.facing);
    const int dy = stepY(snake.facing);
    for (int x = snake.x + dx, y = snake.y + dy; venomPasses(x, y); x += dx, y += dy) {
        if (!playerAt(x, y))
            continue;
        Mover drop;
        drop.x = snake.x;
        drop.y = snake.y;
        setOff(drop, snake.facing, kVenomTicks);
        _venom.push_back(drop);
        snake.rest = kSnakeRestTicks;
        _happened |= happening::kSpit;
        if (playerAt(drop.x, drop.y))
            die(Death::kVenom);
        return;
    }
}

void World::moveVenom() {
    for (Mover &v : _venom) {
        if (v.left == 0) {
            if (!venomPasses(v.x + stepX(v.facing), v.y + stepY(v.facing))) {
                v.gone = true;
                continue;
            }
            setOff(v, v.facing, kVenomTicks);
            if (playerAt(v.x, v.y))
                die(Death::kVenom);
        }
        --v.left;
    }
    std::erase_if(_venom, [](const Mover &v) { return v.gone; });
}

void World::updateGates() {
    uint8_t held = 0;
    for (const size_t i : _plates)
        if (pressed(int(i % size_t(_width)), int(i / size_t(_width))))
            held |= uint8_t(1 << _colors[i]);
    const uint8_t swapped = _toggled ^ held;
    if (_swapped == swapped)
        return;
    _swapped = swapped;
    _happened |= happening::kGates;
}

uint64_t World::hash() const {
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < _ground.size(); ++i)
        h = mixed(h, uint64_t(_ground[i]) << 8 | uint64_t(_items[i]));
    const auto one = [this](const Mover &m, bool facing) {
        uint64_t v = mixed(uint64_t(m.kind) + 1, index(m.x, m.y));
        v = mixed(v, uint64_t(m.left) << 16 | uint64_t(m.rest) << 8 | uint64_t(facing ? m.facing : Direction::kNone));
        return mixed(v, 0x9e3779b97f4a7c15ull);
    };
    // Added up, so that two boulders that changed places count as the same.
    uint64_t sum = 0;
    for (const Mover &m : _movers)
        if (!m.gone)
            sum += one(m, true);
    for (const Mover &v : _venom)
        sum += one(v, true);
    h = mixed(h, sum);
    h = mixed(h, one(_player, ground(_player.x, _player.y) == Ground::kIce));
    for (int k : _keys)
        h = mixed(h, uint64_t(k));
    return mixed(h, uint64_t(int64_t(_gemsLeft)) << 8 | uint64_t(_toggled));
}

} // namespace reluva::tilepuzzle
