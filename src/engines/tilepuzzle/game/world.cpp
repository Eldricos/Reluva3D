// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/game/world.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

// Steps of FNV-1a, a whole value at a time.
uint64_t mixed(uint64_t h, uint64_t v) {
    h = (h ^ v) * 0x100000001b3ull;
    return h ^ (h >> 29);
}

Mover placed(Thing thing, int x, int y) {
    Mover m;
    m.kind = thing.kind;
    m.facing = thing.facing;
    m.linkColor = thing.linkColor;
    m.x = m.fromX = int16_t(x);
    m.y = m.fromY = int16_t(y);
    return m;
}

int stepTicks(ThingKind creature) {
    switch (creature) {
    case ThingKind::kBeetle:
        return kBeetleTicks;
    case ThingKind::kMummy:
        return kMummyTicks;
    case ThingKind::kGolem:
        return kGolemTicks;
    default:
        return kSpiderTicks;
    }
}

} // namespace

World::World(const Level &level)
    : _width(level.width()), _height(level.height()), _ground(size_t(_width) * size_t(_height)),
      _colors(_ground.size()), _items(_ground.size()), _occupants(_ground.size()), _gemsLeft(level.gemsToOpen()),
      _dark(level.dark), _limit(level.timeLimit * kTicksPerSecond) {
    _player.kind = ThingKind::kPlayer;
    _player.facing = Direction::kDown;
    for (int y = 0; y < _height; ++y)
        for (int x = 0; x < _width; ++x) {
            const size_t i = index(x, y);
            _ground[i] = level.ground(x, y);
            _colors[i] = uint8_t(level.linkColor(x, y));
            if (_ground[i] == Ground::kGemGate)
                _gemGates.emplace_back(i, _gemsLeft - level.gateGems(x, y));
            if (_ground[i] == Ground::kPlate)
                _plates.push_back(i);
            if (_ground[i] == Ground::kGoal)
                _goals.push_back(i);
            if (_ground[i] == Ground::kCrystal)
                _crystals.push_back(i);
            if (_ground[i] == Ground::kLever)
                _levers.push_back({i, level.leverTurn(x, y)});
            if (lampDirection(_ground[i]) != Direction::kNone)
                _lamps.push_back(i);
            if (pipeDirection(_ground[i]) != Direction::kNone)
                _pipes.push_back(i);
            if (makerDirection(_ground[i]) != Direction::kNone)
                _makers.push_back(i);
            if (const Direction d = spearDirection(_ground[i]); d != Direction::kNone)
                _spears.push_back({x, y, d, 0});
            if (isControl(_ground[i]))
                _prompts |= uint8_t(1 << _colors[i]);
            int toX = 0;
            int toY = 0;
            if (_ground[i] == Ground::kTeleporter && level.leadsTo(x, y, toX, toY))
                _teleports.emplace_back(i, index(toX, toY));
            if (const uint8_t sides = level.thinWalls(x, y); sides != 0) {
                _thinWalls.resize(_ground.size());
                _thinWalls[i] = sides;
            }
            const Thing t = level.thing(x, y);
            Mover m = placed(t, x, y);
            if (t.kind == ThingKind::kPlayer) {
                m.facing = Direction::kDown;
                _player = m;
            } else if (isItem(t.kind)) {
                _items[i] = t.kind;
            } else if (isBurrow(_ground[i]) && isCreature(t.kind) && !isShooter(t.kind)) {
                _burrows.push_back({i, t});
            } else if (t.kind != ThingKind::kNone) {
                _movers.push_back(m);
                _occupants[i] = uint16_t(_movers.size());
            }
        }
    for (size_t i = 0; i < _ground.size(); ++i)
        if (isHidden(_ground[i])) {
            const int x = int(i % size_t(_width));
            const int y = int(i / size_t(_width));
            _disguises.emplace_back(i, _ground[i] == Ground::kInvisibleWall
                                           ? nearest(x, y, Ground::kFloor, Ground::kFlagstones)
                                           : nearest(x, y, Ground::kWall, Ground::kBrick));
        }
    if (_dark)
        _seen.resize(_ground.size());
    if (!_lamps.empty())
        _beams.resize(_ground.size());
    if (!_pipes.empty())
        _flow.resize(_ground.size(), Direction::kNone);
    look();
    updateBeams();
    updateGates();
    updateGoals();
    updateFlow();
    _happened = 0;
    _prompted = 0; // a plate held down from the start
}

Mover *World::occupant(int x, int y) {
    const uint16_t i = _occupants[index(x, y)];
    return i ? &_movers[size_t(i - 1)] : nullptr;
}

const Mover *World::occupant(int x, int y) const {
    const uint16_t i = _occupants[index(x, y)];
    return i ? &_movers[size_t(i - 1)] : nullptr;
}

bool World::leadsTo(int x, int y, int &toX, int &toY) const {
    for (const auto &[from, to] : _teleports)
        if (from == index(x, y)) {
            toX = int(to % size_t(_width));
            toY = int(to / size_t(_width));
            return true;
        }
    return false;
}

Ground World::nearest(int x, int y, Ground first, Ground second) const {
    for (int far = 1; far < std::max(_width, _height); ++far)
        for (const Direction d : kDirections) {
            const int atX = x + far * stepX(d);
            const int atY = y + far * stepY(d);
            if (inside(atX, atY) && (ground(atX, atY) == first || ground(atX, atY) == second))
                return ground(atX, atY);
        }
    return first;
}

Ground World::looksLike(int x, int y) const {
    const Ground g = ground(x, y);
    if (!isHidden(g))
        return g;
    const auto at = std::find_if(_disguises.begin(), _disguises.end(),
                                 [cell = index(x, y)](const auto &known) { return known.first == cell; });
    return at == _disguises.end() ? g : at->second;
}

int World::gateGemsLeft(int x, int y) const {
    const auto at = std::find_if(_gemGates.begin(), _gemGates.end(),
                                 [cell = index(x, y)](const auto &known) { return known.first == cell; });
    return at == _gemGates.end() ? 0 : _gemsLeft - at->second;
}

bool World::sees(int x, int y) const {
    const int dx = 2 * (x - _player.x);
    const int dy = 2 * (y - _player.y);
    return !_dark || dx * dx + dy * dy <= sight() * sight();
}

void World::look() {
    if (!_dark)
        return;
    const int far = sight() / 2;
    for (int y = std::max(0, _player.y - far); y <= std::min(_height - 1, _player.y + far); ++y)
        for (int x = std::max(0, _player.x - far); x <= std::min(_width - 1, _player.x + far); ++x)
            if (sees(x, y))
                _seen[index(x, y)] = true;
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
    const bool isPlayer = mover.kind == ThingKind::kPlayer;
    if (isIce(g))
        return isPlayer && wears(ThingKind::kSpikedBoots) ? Direction::kNone : mover.facing;
    return isPlayer && wears(ThingKind::kHeavyBoots) ? Direction::kNone : rollerDirection(g);
}

bool World::walledOff(int x, int y, Direction d) const {
    return (thinWalls(x - stepX(d), y - stepY(d)) >> int(d) & 1) != 0 || !isOpenTo(ground(x, y), turned(d, 2)) ||
           !isOpenTo(ground(x - stepX(d), y - stepY(d)), d);
}

bool World::boulderCanGo(const Mover &boulder, Direction d) const {
    const int x = boulder.x + stepX(d);
    const int y = boulder.y + stepY(d);
    if (!inside(x, y) || holds(boulder.x, boulder.y) || playerAt(x, y) || occupant(x, y) ||
        item(x, y) != ThingKind::kNone || walledOff(x, y, d) || speared(x, y))
        return false;
    const Ground g = ground(x, y);
    if (isGate(g))
        return gateOpen(x, y);
    if (const Direction way = oneWayDirection(g); way != Direction::kNone)
        return way == d;
    return !isWall(g) && !isBurrow(g) && doorColor(g) < 0 && !hasText(g) && !isPlayersOnly(g) && g != Ground::kExit;
}

bool World::playerCanGo(Direction d) const {
    const int x = _player.x + stepX(d);
    const int y = _player.y + stepY(d);
    if (!inside(x, y) || holds(_player.x, _player.y) || walledOff(x, y, d))
        return false;
    const Ground g = ground(x, y);
    if (isWall(g) || isBurrow(g) || (g == Ground::kExit && !exitOpen()))
        return false;
    if (isGate(g) && !gateOpen(x, y))
        return false;
    if (const int color = doorColor(g); color >= 0 && keys(color) == 0)
        return false;
    if (const Direction way = oneWayDirection(g); way != Direction::kNone && way != d)
        return false;
    const Mover *m = occupant(x, y);
    if (m && isPushed(m->kind))
        return m->left == 0 && boulderCanGo(*m, d);
    if (m && isAtRest(*m))
        return false;
    return true; // any other creature doesn't stop the player: walking into it is their mistake
}

bool World::creatureCanGo(const Mover &creature, Direction d) const {
    const int x = creature.x + stepX(d);
    const int y = creature.y + stepY(d);
    if (!inside(x, y) || holds(creature.x, creature.y) || occupant(x, y) || item(x, y) != ThingKind::kNone ||
        walledOff(x, y, d) || flow(x, y) != Direction::kNone || speared(x, y))
        return false;
    switch (ground(x, y)) {
    case Ground::kFloor:
    case Ground::kFlagstones:
    case Ground::kSteppingStone:
    case Ground::kBrazier:
    case Ground::kGoal:
    case Ground::kMine:
    case Ground::kSwitch:
    case Ground::kPlate:
    case Ground::kTrapSet:
    case Ground::kTrapOpen:
        return true;
    case Ground::kGemGate:
    case Ground::kGateShut:
    case Ground::kGateOpen:
    case Ground::kBurrowShut:
    case Ground::kBurrowOpen:
        return gateOpen(x, y);
    case Ground::kJetsOff:
    case Ground::kJetsOn:
        return !burning(x, y);
    case Ground::kOneWayUp:
    case Ground::kOneWayRight:
    case Ground::kOneWayDown:
    case Ground::kOneWayLeft:
        return oneWayDirection(ground(x, y)) == d;
    default:
        return false;
    }
}

bool World::shotPasses(int x, int y, Direction d) const {
    return inside(x, y) && !occupant(x, y) && isClear(x, y, d);
}

bool World::isClear(int x, int y, Direction d) const {
    if (walledOff(x, y, d))
        return false;
    const Ground g = ground(x, y);
    if (isGate(g))
        return gateOpen(x, y);
    if (const Direction way = oneWayDirection(g); way != Direction::kNone)
        return way == d;
    return !isWall(g) && !isBurrow(g) && doorColor(g) < 0 && !hasText(g) && !isPlayersOnly(g) && g != Ground::kExit;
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
    if (mover.isShot || mover.kind == ThingKind::kPlayer)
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
    const bool wasOpen = exitOpen();
    std::erase_if(_blasts, [](Blast &b) { return --b.left == 0; });
    movePlayer(held);
    for (size_t i = 0; i < _movers.size() && _status == Status::kPlaying; ++i) {
        Mover &m = _movers[i];
        if (m.gone)
            continue;
        if (isPushed(m.kind))
            moveBoulder(m);
        else if (isShooter(m.kind))
            watch(m);
        else
            moveCreature(m);
    }
    if (_status == Status::kPlaying)
        moveShots();
    updateBeams();
    updateGates();
    updateGoals();
    updateFlow();
    if (exitOpen() && !wasOpen)
        _happened |= happening::kExitOpened;
    if (_status == Status::kPlaying)
        washAway();
    if (_status == Status::kPlaying)
        burn();
    if (_status == Status::kPlaying)
        updateSpears();
    if (_status == Status::kPlaying)
        updateBurrows();
    updateMakers();
    if (_limit > 0 && _ticks >= _limit)
        die(Death::kTime);
}

void World::movePlayer(Direction held) {
    const bool wasPulling = std::exchange(_isPulling, false);
    if (_player.left == 0) {
        const Direction d = carried(_player);
        if (d != Direction::kNone && playerCanGo(d)) {
            playerGoes(d, kSlideTicks);
        } else if (held != Direction::kNone) {
            _player.facing = held;
            const int x = _player.x + stepX(held);
            const int y = _player.y + stepY(held);
            if (playerCanGo(held)) {
                ++_moves;
                playerGoes(held, kWalkTicks);
            } else if (!inside(x, y) || holds(_player.x, _player.y) || walledOff(x, y, held)) {
                return;
            } else if (Mover *m = occupant(x, y); m && m->kind == ThingKind::kKeg && m->left == 0) {
                light(*m);
            } else {
                if (ground(x, y) == Ground::kLever) {
                    _isPulling = true;
                    if (!wasPulling)
                        pull(index(x, y));
                }
                touch(x, y);
            }
        }
    }
    if (_status == Status::kPlaying && _player.left > 0 && --_player.left == 0)
        playerArrives();
}

void World::playerGoes(Direction d, int ticks) {
    const int x = _player.x + stepX(d);
    const int y = _player.y + stepY(d);
    if (Mover *m = occupant(x, y); m && isPushed(m->kind)) {
        setOff(*m, d, ticks);
        _happened |= happening::kPush;
    }
    if (const int color = doorColor(ground(x, y)); color >= 0) {
        --_keys[size_t(color)];
        _ground[index(x, y)] = Ground::kFloor;
        _happened |= happening::kDoor;
    }
    if (Ground &dirt = _ground[index(x, y)]; dirt == Ground::kDirt) {
        dirt = Ground::kFloor;
        _happened |= happening::kDig;
    }
    if (Ground &left = _ground[index(_player.x, _player.y)]; left == Ground::kCrumbling) {
        left = Ground::kPit;
        _happened |= happening::kCrumble;
    }
    setOff(_player, d, ticks);
    look();
    // Caught now, not once both have moved: they'd pass through each other.
    if (occupant(x, y))
        die(Death::kCaught);
    for (const Mover &v : _shots)
        if (v.x == x && v.y == y)
            die(deathBy(v));
}

void World::touch(int x, int y) {
    Ground &g = _ground[index(x, y)];
    if (g == Ground::kSecretDoor) {
        g = Ground::kFloor;
        _happened |= happening::kDoor;
    } else if (g == Ground::kInvisibleWall) {
        g = nearest(x, y, Ground::kWall, Ground::kBrick);
    } else if (pipeDirection(g) != Direction::kNone) {
        breakPipe(index(x, y));
    }
}

bool World::pulled(int x, int y) const {
    return std::any_of(_levers.begin(), _levers.end(),
                       [cell = index(x, y)](const Lever &l) { return l.cell == cell && l.isPulled; });
}

void World::pull(size_t cell) {
    const auto at = std::find_if(_levers.begin(), _levers.end(), [cell](const Lever &l) { return l.cell == cell; });
    if (at == _levers.end() || at->isPulled)
        return;
    const uint8_t color = _colors[cell];
    // Those of a colour with the same turn go in any order.
    bool isItsTurn = true;
    bool isLast = true;
    for (const Lever &l : _levers) {
        if (_colors[l.cell] != color || l.isPulled || l.cell == cell)
            continue;
        isLast = false;
        isItsTurn &= l.turn >= at->turn;
    }
    if (isItsTurn) {
        at->isPulled = true;
        _happened |= happening::kLever;
        if (isLast) {
            _levered |= uint8_t(1 << color);
            _prompted |= uint8_t(1 << color);
        }
        return;
    }
    _happened |= happening::kSprungBack;
    for (Lever &l : _levers)
        if (_colors[l.cell] == color)
            l.isPulled = false;
}

void World::breakPipe(size_t cell) {
    _ground[cell] = Ground::kPipeBroken;
    std::erase(_pipes, cell);
    _happened |= happening::kPipe;
}

void World::pickUp() {
    ThingKind &item = _items[index(_player.x, _player.y)];
    if (item == ThingKind::kGem) {
        _happened |= happening::kGem;
        --_gemsLeft;
        if (std::any_of(_gemGates.begin(), _gemGates.end(),
                        [this](const auto &gate) { return gate.second == _gemsLeft; }))
            _happened |= happening::kGates;
    } else if (item == ThingKind::kTreasure) {
        ++_treasures;
        _happened |= happening::kTreasure;
    } else if (const int color = keyColor(item); color >= 0) {
        ++_keys[size_t(color)];
        _happened |= happening::kKey;
    } else if (isWorn(item)) {
        _worn |= uint8_t(1 << (int(item) - int(ThingKind::kSpikedBoots)));
        _happened |= happening::kKey;
        look();
    }
    item = ThingKind::kNone;
}

void World::playerArrives() {
    pickUp();
    if (holds(_player.x, _player.y))
        _happened |= happening::kSnap;
    const size_t i = index(_player.x, _player.y);
    switch (_ground[i]) {
    case Ground::kWater:
        if (!wears(ThingKind::kFlippers))
            die(Death::kDrowned);
        if (_status == Status::kDied || ground(_player.fromX, _player.fromY) != Ground::kWater)
            _happened |= happening::kSplash;
        break;
    case Ground::kPit:
        die(Death::kFell);
        break;
    case Ground::kMine:
        setOffMine(_player.x, _player.y);
        die(Death::kMine);
        break;
    case Ground::kSwitch:
        toggle(i);
        break;
    case Ground::kTeleporter:
        teleportPlayer();
        break;
    case Ground::kIceCornerUpLeft:
    case Ground::kIceCornerUpRight:
    case Ground::kIceCornerDownRight:
    case Ground::kIceCornerDownLeft:
        if (!wears(ThingKind::kSpikedBoots))
            _player.facing = slideDirection(ground(_player.x, _player.y), _player.facing);
        break;
    case Ground::kBrazier:
        if (std::exchange(_dark, false))
            _happened |= happening::kLight;
        break;
    case Ground::kThief:
        if (std::exchange(_worn, uint8_t(0)) != 0)
            _happened |= happening::kRobbed;
        break;
    case Ground::kExit:
        _status = Status::kWon;
        _happened |= happening::kWon;
        break;
    default:
        break;
    }
}

void World::teleportPlayer() {
    int x = 0;
    int y = 0;
    // With something on the other end, the player stays, and can step on again.
    if (!leadsTo(_player.x, _player.y, x, y) || occupant(x, y))
        return;
    _player.x = _player.fromX = int16_t(x);
    _player.y = _player.fromY = int16_t(y);
    _happened |= happening::kTeleport;
    look();
    for (const Mover &v : _shots)
        if (v.x == x && v.y == y)
            die(deathBy(v));
    pickUp();
}

void World::moveBoulder(Mover &boulder) {
    if (boulder.rest > 0 && --boulder.rest == 0)
        return blowUp(boulder);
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
    if (--boulder.left == 0)
        boulderArrives(boulder);
}

void World::boulderArrives(Mover &boulder) {
    const size_t i = index(boulder.x, boulder.y);
    int x = 0;
    int y = 0;
    if (holds(boulder.x, boulder.y))
        _happened |= happening::kSnap;
    switch (_ground[i]) {
    case Ground::kMine:
        if (boulder.kind == ThingKind::kKeg)
            return blowUp(boulder);
        setOffMine(boulder.x, boulder.y);
        return remove(boulder);
    case Ground::kWater:
    case Ground::kPit:
        _happened |= _ground[i] == Ground::kWater ? happening::kSplash : happening::kCrumble;
        if (boulder.kind == ThingKind::kBoulder)
            _ground[i] = _ground[i] == Ground::kWater ? Ground::kSteppingStone : Ground::kFloor;
        remove(boulder);
        return;
    case Ground::kFire:
        if (boulder.kind == ThingKind::kBoulder) {
            _ground[i] = Ground::kFloor;
            _happened |= happening::kBurn;
        }
        break;
    case Ground::kSwitch:
        toggle(i);
        break;
    case Ground::kTeleporter:
        if (!leadsTo(boulder.x, boulder.y, x, y) || occupant(x, y) || playerAt(x, y) ||
            item(x, y) != ThingKind::kNone || speared(x, y))
            break;
        std::swap(_occupants[i], _occupants[index(x, y)]);
        boulder.x = boulder.fromX = int16_t(x);
        boulder.y = boulder.fromY = int16_t(y);
        _happened |= happening::kTeleport;
        break;
    case Ground::kIce:
    case Ground::kIceCornerUpLeft:
    case Ground::kIceCornerUpRight:
    case Ground::kIceCornerDownRight:
    case Ground::kIceCornerDownLeft:
        boulder.facing = slideDirection(_ground[i], boulder.facing); // the way it slides on
        return;
    default:
        break;
    }
    boulder.facing = Direction::kNone;
}

void World::light(Mover &keg) {
    if (keg.rest > 0)
        return;
    keg.rest = kFuseTicks;
    _happened |= happening::kFuse;
}

void World::blowUp(Mover &keg) {
    remove(keg);
    _blasts.push_back({keg.x, keg.y, 1, kBlastTicks});
    _happened |= happening::kBlast;
    for (int y = keg.y - 1; y <= keg.y + 1; ++y)
        for (int x = keg.x - 1; x <= keg.x + 1; ++x) {
            if (!inside(x, y))
                continue;
            if (Ground &g = _ground[index(x, y)];
                g == Ground::kCrackedWall || g == Ground::kFire || g == Ground::kMine || g == Ground::kDirt)
                g = Ground::kFloor;
            else if (pipeDirection(g) != Direction::kNone)
                breakPipe(index(x, y));
            Mover *m = occupant(x, y);
            if (m && isCreature(m->kind))
                remove(*m);
            else if (m && m->kind == ThingKind::kKeg && (m->rest == 0 || m->rest > kChainTicks))
                m->rest = kChainTicks;
            if (playerAt(x, y))
                die(Death::kBlast);
        }
}

void World::setOffMine(int x, int y) {
    _ground[index(x, y)] = Ground::kFloor;
    _blasts.push_back({x, y, 0, kBlastTicks});
    _happened |= happening::kBlast;
}

void World::remove(Mover &mover) {
    mover.gone = true;
    _occupants[index(mover.x, mover.y)] = 0;
}

void World::moveCreature(Mover &creature) {
    if (creature.left == 0) {
        if (isAtRest(creature))
            return;
        std::array<Direction, 4> tries{Direction::kNone, Direction::kNone, Direction::kNone, Direction::kNone};
        const Direction f = creature.facing;
        if (creature.kind == ThingKind::kSpider) {
            tries = {turned(f, 3), f, turned(f, 1), turned(f, 2)};
        } else if (creature.kind == ThingKind::kScorpion) {
            tries = {turned(f, 1), f, turned(f, 3), turned(f, 2)};
        } else if (creature.kind == ThingKind::kBeetle || creature.kind == ThingKind::kGolem) {
            tries = {f, turned(f, 2), Direction::kNone, Direction::kNone};
        } else {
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
        setOff(creature, *way, stepTicks(creature.kind));
        if (playerAt(creature.x, creature.y))
            die(Death::kCaught);
    }
    if (--creature.left > 0)
        return;
    const Ground g = ground(creature.x, creature.y);
    if (holds(creature.x, creature.y))
        _happened |= happening::kSnap;
    if (g == Ground::kSwitch)
        toggle(index(creature.x, creature.y));
    else if (g == Ground::kMine)
        setOffMine(creature.x, creature.y);
    if (isBurrow(g) || g == Ground::kMine)
        remove(creature);
}

void World::watch(Mover &shooter) {
    if (shooter.rest > 0) {
        --shooter.rest;
        return;
    }
    const Direction d = shooter.facing;
    int x = shooter.x + stepX(d);
    int y = shooter.y + stepY(d);
    for (; !playerAt(x, y); x += stepX(d), y += stepY(d))
        if (!shotPasses(x, y, d))
            return;
    if (!shotPasses(x, y, d))
        return;
    const bool isDart = shooter.kind == ThingKind::kStatue;
    Mover shot;
    shot.kind = shooter.kind;
    shot.isShot = true;
    shot.x = shooter.x;
    shot.y = shooter.y;
    setOff(shot, d, isDart ? kDartTicks : kVenomTicks);
    _shots.push_back(shot);
    shooter.rest = isDart ? kStatueRestTicks : kSnakeRestTicks;
    _happened |= isDart ? happening::kDart : happening::kSpit;
    if (playerAt(shot.x, shot.y))
        die(deathBy(shot));
}

void World::moveShots() {
    for (Mover &v : _shots) {
        if (v.left == 0) {
            const int x = v.x + stepX(v.facing);
            const int y = v.y + stepY(v.facing);
            if (!shotPasses(x, y, v.facing)) {
                v.gone = true;
                if (Mover *m = inside(x, y) && !walledOff(x, y, v.facing) ? occupant(x, y) : nullptr;
                    m && m->kind == ThingKind::kKeg)
                    light(*m);
                continue;
            }
            setOff(v, v.facing, v.total);
            if (playerAt(v.x, v.y))
                die(deathBy(v));
        }
        --v.left;
    }
    std::erase_if(_shots, [](const Mover &v) { return v.gone; });
}

// A gate's bars let light through, shut or not: so no crystal can cut off its own beam.
void World::updateBeams() {
    std::fill(_beams.begin(), _beams.end(), uint8_t(0));
    const auto side = [](Direction d) { return uint8_t(1 << int(d)); };
    for (const size_t lamp : _lamps) {
        Direction d = lampDirection(_ground[lamp]);
        int x = int(lamp % size_t(_width));
        int y = int(lamp / size_t(_width));
        // It can't go round for ever: a beam goes back the way it came, and would have to come from there as well.
        while (inside(x + stepX(d), y + stepY(d)) && !walledOff(x + stepX(d), y + stepY(d), d)) {
            _beams[index(x, y)] |= side(d);
            x += stepX(d);
            y += stepY(d);
            const Ground g = ground(x, y);
            const Mover *m = occupant(x, y);
            const bool isTurned = m && isMirror(m->kind) && m->left == 0;
            const bool passes = !playerAt(x, y) && (!m || isTurned) && (isGate(g) || isClear(x, y, d));
            if (passes || g == Ground::kCrystal)
                _beams[index(x, y)] |= side(turned(d, 2));
            if (!passes)
                break;
            if (isTurned)
                d = reflected(m->kind, d);
        }
    }
}

// Water runs on until something solid stops it, or a pit or other water takes it in.
void World::updateFlow() {
    std::fill(_flow.begin(), _flow.end(), Direction::kNone);
    for (const size_t pipe : _pipes) {
        const Direction d = pipeDirection(_ground[pipe]);
        int x = int(pipe % size_t(_width)) + stepX(d);
        int y = int(pipe / size_t(_width)) + stepY(d);
        for (; inside(x, y) && isClear(x, y, d); x += stepX(d), y += stepY(d)) {
            Ground &g = _ground[index(x, y)];
            const Mover *m = occupant(x, y);
            if (g == Ground::kWater || g == Ground::kPit || (m && (isPushed(m->kind) || isStone(m->kind))))
                break;
            if (g == Ground::kFire) {
                g = Ground::kFloor;
                _happened |= happening::kBurn;
            }
            if (Direction &flow = _flow[index(x, y)]; flow == Direction::kNone)
                flow = d;
        }
    }
}

void World::washAway() {
    if (_flow.empty())
        return;
    if (_player.left == 0 && flow(_player.x, _player.y) != Direction::kNone && !wears(ThingKind::kFlippers)) {
        _happened |= happening::kSplash;
        return die(Death::kDrowned);
    }
    for (Mover &m : _movers)
        if (!m.gone && m.left == 0 && isCreature(m.kind) && !isStone(m.kind) && flow(m.x, m.y) != Direction::kNone) {
            remove(m);
            _happened |= happening::kSplash;
        }
}

void World::updateGates() {
    uint8_t held = 0;
    for (const size_t i : _plates)
        if (pressed(int(i % size_t(_width)), int(i / size_t(_width))))
            held |= uint8_t(1 << _colors[i]);
    for (const size_t i : _crystals)
        if (!_beams.empty() && _beams[i] != 0)
            held |= uint8_t(1 << _colors[i]);
    _prompted |= uint8_t(held & ~_held);
    _held = held;
    const uint8_t swapped = _toggled ^ held ^ _levered ^ _opened;
    if (_swapped == swapped)
        return;
    _swapped = swapped;
    _happened |= happening::kGates;
}

void World::updateGoals() {
    const auto left = std::count_if(_goals.begin(), _goals.end(), [this](size_t cell) {
        const uint16_t i = _occupants[cell];
        return i == 0 || _movers[size_t(i - 1)].kind != ThingKind::kBoulder || _movers[size_t(i - 1)].left > 0;
    });
    if (left < _goalsLeft)
        _happened |= happening::kPlaced;
    _goalsLeft = int(left);
}

void World::burn() {
    if (_player.left == 0 && burning(_player.x, _player.y) && !wears(ThingKind::kFireproofBoots))
        return die(Death::kBurned);
    for (Mover &m : _movers) {
        if (m.gone || m.left > 0 || !burning(m.x, m.y))
            continue;
        if (m.kind == ThingKind::kKeg) {
            light(m);
        } else if (isCreature(m.kind)) {
            remove(m);
            _happened |= happening::kBurn;
        }
    }
}

Mover &World::letOut(const Mover &made, int ticks) {
    // In the place of one that's gone, or a long game would fill up with them.
    auto m = std::find_if(_movers.begin(), _movers.end(), [](const Mover &other) { return other.gone; });
    if (m == _movers.end())
        m = _movers.insert(m, made);
    else
        *m = made;
    _occupants[index(made.x, made.y)] = uint16_t(m - _movers.begin() + 1);
    setOff(*m, made.facing, ticks);
    return *m;
}

void World::updateMakers() {
    const uint8_t prompted = std::exchange(_prompted, uint8_t(0));
    for (const size_t cell : _makers) {
        const uint8_t color = uint8_t(1 << _colors[cell]);
        const Direction d = makerDirection(_ground[cell]);
        const Mover made = placed({ThingKind::kBoulder, d}, int(cell % size_t(_width)), int(cell / size_t(_width)));
        if (((_prompts & color) != 0 && (prompted & color) == 0) || !boulderCanGo(made, d))
            continue;
        letOut(made, kSlideTicks);
        _happened |= happening::kPush;
    }
}

bool World::speared(int x, int y) const {
    return std::any_of(_spears.begin(), _spears.end(), [x, y](const Spear &s) {
        const int far = (x - s.x) * stepX(s.way) + (y - s.y) * stepY(s.way);
        return far > 0 && x == s.x + far * stepX(s.way) && y == s.y + far * stepY(s.way) &&
               s.out > (far - 1) * kSpearTicks;
    });
}

bool World::spearPasses(const Spear &spear, int x, int y) const {
    if (!inside(x, y) || !isClear(x, y, spear.way))
        return false;
    const Mover *m = occupant(x, y);
    return !m || (!isPushed(m->kind) && !isStone(m->kind));
}

void World::updateSpears() {
    for (Spear &s : _spears) {
        const int color = linkColor(s.x, s.y);
        const int at = (_ticks + (kLinkColors - color) * kSpearApartTicks) % kSpearCycleTicks;
        if (worked(color) || at < kSpearCycleTicks - kSpearOutTicks) {
            s.out = std::max(0, s.out - 1);
            continue;
        }
        if (s.out == kSpearReach * kSpearTicks)
            continue;
        const int far = s.out / kSpearTicks + 1;
        const int x = s.x + far * stepX(s.way);
        const int y = s.y + far * stepY(s.way);
        if (s.out % kSpearTicks != 0 || spearPasses(s, x, y))
            ++s.out;
        else if (Mover *m = inside(x, y) && !walledOff(x, y, s.way) ? occupant(x, y) : nullptr;
                 m && m->kind == ThingKind::kKeg)
            light(*m);
    }
    if (_spears.empty())
        return;
    if (speared(_player.x, _player.y))
        die(Death::kSpear);
    for (Mover &m : _movers)
        if (!m.gone && isCreature(m.kind) && !isStone(m.kind) && speared(m.x, m.y)) {
            remove(m);
            _happened |= happening::kSnap;
        }
}

void World::updateBurrows() {
    for (Burrow &b : _burrows) {
        const int x = int(b.cell % size_t(_width));
        const int y = int(b.cell / size_t(_width));
        if (!gateOpen(x, y)) {
            b.wait = 0;
            continue;
        }
        if (b.wait > 0) {
            --b.wait;
            continue;
        }
        const Mover made = placed(b.creature, x, y);
        if (occupant(x, y) || !creatureCanGo(made, made.facing))
            continue;
        const Mover &out = letOut(made, stepTicks(made.kind));
        b.wait = kBurrowTicks;
        if (playerAt(out.x, out.y))
            die(Death::kCaught);
    }
}

void World::setOpened(uint8_t linkColors) {
    _opened = linkColors;
    updateGates();
}

void World::setLevelDoor(int x, int y, const LevelDoor &door) {
    const auto at = std::find_if(_levelDoors.begin(), _levelDoors.end(),
                                 [cell = index(x, y)](const auto &known) { return known.first == cell; });
    if (at == _levelDoors.end())
        _levelDoors.emplace_back(index(x, y), door);
    else
        at->second = door;
}

LevelDoor World::levelDoor(int x, int y) const {
    const auto at = std::find_if(_levelDoors.begin(), _levelDoors.end(),
                                 [cell = index(x, y)](const auto &known) { return known.first == cell; });
    return at == _levelDoors.end() ? LevelDoor() : at->second;
}

size_t World::size() const {
    const auto bytes = [](const auto &list) { return list.size() * sizeof(list[0]); };
    return sizeof(World) + bytes(_ground) + bytes(_colors) + bytes(_items) + bytes(_thinWalls) + bytes(_occupants) +
           bytes(_plates) + bytes(_goals) + bytes(_lamps) + bytes(_crystals) + bytes(_pipes) + bytes(_levers) +
           bytes(_beams) + bytes(_flow) + bytes(_teleports) + bytes(_gemGates) + bytes(_levelDoors) +
           bytes(_disguises) + bytes(_burrows) + bytes(_makers) + bytes(_spears) + bytes(_movers) + bytes(_shots) +
           bytes(_blasts) + _seen.size() / 8;
}

uint64_t World::hash() const {
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < _ground.size(); ++i)
        h = mixed(h, uint64_t(_ground[i]) << 8 | uint64_t(_items[i]));
    const auto one = [this](const Mover &m, bool facing) {
        uint64_t v = mixed(uint64_t(m.kind) + 1, index(m.x, m.y));
        v = mixed(v, uint64_t(m.linkColor) << 24 | uint64_t(m.left) << 16 | uint64_t(m.rest) << 8 |
                         uint64_t(facing ? m.facing : Direction::kNone));
        return mixed(v, 0x9e3779b97f4a7c15ull);
    };
    // Added up, so that two boulders that changed places count as the same.
    uint64_t sum = 0;
    for (const Mover &m : _movers)
        if (!m.gone)
            sum += one(m, true);
    for (const Mover &v : _shots)
        sum += one(v, true);
    h = mixed(h, sum);
    h = mixed(h, one(_player, isIce(ground(_player.x, _player.y))));
    for (int k : _keys)
        h = mixed(h, uint64_t(k));
    for (const Burrow &b : _burrows)
        h = mixed(h, b.wait);
    for (const Lever &l : _levers)
        h = mixed(h, l.isPulled ? 1 : 0);
    for (const Spear &s : _spears)
        h = mixed(h, uint64_t(s.out));
    if (!_spears.empty())
        h = mixed(h, uint64_t(_ticks % kSpearCycleTicks));
    return mixed(h, uint64_t(int64_t(_gemsLeft)) << 16 | uint64_t(_worn) << 8 | uint64_t(_toggled ^ _opened));
}

} // namespace reluva::tilepuzzle
