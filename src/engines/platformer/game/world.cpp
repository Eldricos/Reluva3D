// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/game/world.h"

#include "common/random.h"
#include "engines/platformer/game/objects.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace reluva::platformer {

namespace {

const TileInfo kWall = {side::kAll};
const TileInfo kOpen = {};
// A ladder's top as the world has it, by the sides its tile is solid on besides.
const std::array<TileInfo, 16> kLadderTops = [] {
    std::array<TileInfo, 16> tops{};
    for (size_t i = 0; i < tops.size(); ++i)
        tops[i] = {uint8_t(i | side::kTop), Slope::kNone, TileKind::kLadder};
    return tops;
}();

// How far a platform can have risen past the feet in a tick and still catch them.
constexpr int kPlatformGrace = 5 * kUnit;

} // namespace

int surfaceOf(const TileInfo &info, int tx, int ty, int x) {
    if (info.slope == Slope::kNone)
        return ty * kTileUnits;
    const int px = std::clamp((x >> 4) - tx * kTileSize, 0, kTileSize - 1);
    return ty * kTileUnits + slopeHeight(info.slope, px) * kUnit;
}

Box Player::box() const {
    if (state == PlayerState::kMap)
        return {x - kMapHalfWidth, y - kMapHeight, x + kMapHalfWidth, y};
    return {x - kPlayerHalfWidth, y - kPlayerHeight, x + kPlayerHalfWidth, y};
}

World::World(const Level &level, const std::string &file, const TileSet &tiles, const Project &project, int skill,
             const Carried &carried, const std::set<std::string> &taken, const std::set<std::string> &done, int players)
    : _level(level), _file(file), _tiles(&tiles), _project(&project), _skill(skill), _carried(carried), _taken(taken),
      _count(players == 2 && level.kind != LevelKind::kMap ? 2 : 1) {
    // Seeded by the level's file, so a level plays the same each time.
    _random.seed(levelSeed(file));
    if (project.extraLife > 0 && _carried.nextLife <= _carried.score)
        _carried.nextLife = (_carried.score / project.extraLife + 1) * project.extraLife;
    _arrows.assign(size_t(_level.width) * size_t(_level.height), 0);
    for (const EnemyType &type : project.enemies)
        _patterns.push_back(parsePattern(type.pattern));
    for (size_t i = 0; i < _level.objects.size(); ++i)
        spawn(_level.objects[i], int(i), done);
    _actors.insert(_actors.end(), _spawned.begin(), _spawned.end());
    _spawned.clear();
    // A collection's members, those placed at the difficulty and not taken already; with none, it's done before
    // play. A word without letters there isn't there either, neither to spell nor shown.
    for (Actor &c : _actors) {
        if (c.type == ActorType::kWord) {
            c.on = !c.id.empty() && std::any_of(_actors.begin(), _actors.end(), [&](const Actor &a) {
                return a.type == ActorType::kItem && ItemKind(a.kind) == ItemKind::kLetter && a.target == c.id;
            });
            c.alive = c.on;
            continue;
        }
        if (c.type != ActorType::kCounter)
            continue;
        c.value = int(std::count_if(_actors.begin(), _actors.end(),
                                    [&](const Actor &a) { return !c.id.empty() && inSet(a, c.id); }));
        if (c.value == 0)
            finishSet(c, true);
        else if (c.kind & 2)
            ++_secrets;
    }
    placeBlocks();
    // Only made here, and their places never reused in play.
    for (size_t i = 0; i < _actors.size(); ++i) {
        const ActorType type = _actors[i].type;
        // A crusher's or crate's top is a floor as a platform's is; its sides and bottom are walls too.
        if (type == ActorType::kPlatform || type == ActorType::kFallPlatform || type == ActorType::kCrusher ||
            type == ActorType::kCrate)
            _platforms.push_back(int(i));
        if (type == ActorType::kCrusher || type == ActorType::kCrate)
            _solids.push_back(int(i));
        if (type == ActorType::kCrate)
            _crates.push_back(int(i));
        if (type == ActorType::kRope)
            _ropes.push_back(int(i));
        if (type == ActorType::kFlood)
            _floods.push_back(int(i));
        if (type == ActorType::kScroll)
            _scrolls.push_back(int(i));
    }
    startPosition(_respawnX, _respawnY);
    placePlayer(_respawnX, _respawnY);
    for (const int i : _scrolls)
        if (_actors[size_t(i)].on)
            startScroll(_actors[size_t(i)]);
    _start = std::make_shared<const Start>(Start{_level.planes, _actors});
}

uint32_t World::below(uint32_t n) {
    return random::below(_random, n);
}

void World::startPosition(int &x, int &y) const {
    for (const LevelObject &object : _level.objects)
        if (object.type == "start") {
            x = object.x * kTileUnits + kTileUnits / 2;
            y = (object.y + 1) * kTileUnits;
            return;
        }
    x = kTileUnits / 2;
    y = kTileUnits;
}

void World::placePlayer(int x, int y) {
    for (int i = 0; i < _count; ++i) {
        Player &p = _players[size_t(i)];
        const int dir = p.dir;
        p = Player{};
        p.x = x;
        p.y = y;
        p.dir = dir;
        p.state = isMap() ? PlayerState::kMap : PlayerState::kGround;
        p.health = isMap() ? 0 : fullHealth();
        p.teleporter = padUnder(p);
    }
    _apart = 0;
    // On a map, where they came on is where a wanderer sends them back to, till they stand on an entrance; and put
    // where one is walking, they have a moment to step out of its way.
    if (isMap()) {
        _respawnX = x;
        _respawnY = y;
        if (wanderers())
            _players[0].safeTicks = kRespawnSafeTicks;
    }
}

int World::padUnder(const Player &p) const {
    // Put on one worked by touch, the player isn't sent on till they've stepped off it and come back.
    if (isMap())
        return -1;
    const Box body = p.box();
    for (size_t i = 0; i < _actors.size(); ++i) {
        const Actor &a = _actors[i];
        if (a.alive && a.type == ActorType::kTeleport && a.value == 1 && body.overlaps(a.box()))
            return int(i);
    }
    return -1;
}

void World::respawn() {
    startAt(_respawnX, _respawnY);
    for (int i = 0; i < _count; ++i)
        _players[size_t(i)].safeTicks = kRespawnSafeTicks;
}

void World::giveKeys() {
    for (int &held : _keys)
        held = std::max(held, 1);
}

bool World::inWall(int which) const {
    const Box body = _players[size_t(which)].box();
    // A crusher or crate is as solid as a wall.
    if (crusherIn(body))
        return true;
    for (int ty = body.top >> 8; ty <= (body.bottom - 1) >> 8; ++ty)
        for (int tx = body.left >> 8; tx <= (body.right - 1) >> 8; ++tx)
            if (tileAt(tx, ty).solid == side::kAll && tileAt(tx, ty).slope == Slope::kNone)
                return true;
    return false;
}

bool World::standing(int which) const {
    const Player &p = _players[size_t(which)];
    return which < _count && !p.out && p.state != PlayerState::kDead;
}

int World::leader() const {
    return _count == 2 && !standing(0) && standing(1) ? 1 : 0;
}

int World::targetOf(const Actor &a) const {
    // By how far across and up and down together; with nobody standing, the first.
    int best = 0;
    int64_t bestDistance = -1;
    for (int i = 0; i < _count; ++i) {
        if (_count > 1 && !standing(i))
            continue;
        const Player &p = _players[size_t(i)];
        const int64_t distance = std::abs(int64_t(p.x) - a.x) + std::abs(int64_t(p.y) - a.y);
        if (bestDistance < 0 || distance < bestDistance) {
            best = i;
            bestDistance = distance;
        }
    }
    return best;
}

void World::startAt(int x, int y) {
    _respawnX = x;
    _respawnY = y;
    placePlayer(x, y);
    _outcome = Outcome::kPlaying;
    _enter.clear();
    // One going goes again from where they're put, else they'd be behind its view, or crushed at once; one stopped
    // stays stopped there.
    for (const int i : _scrolls)
        if (_actors[size_t(i)].state == kScrollGoing)
            startScroll(_actors[size_t(i)]);
}

const Actor *World::entranceHere() const {
    if (_players[0].state != PlayerState::kMap)
        return nullptr;
    const Box feet = _players[0].box();
    for (const Actor &a : _actors)
        if (a.alive && a.type == ActorType::kEntrance && feet.overlaps(a.box()))
            return &a;
    return nullptr;
}

bool World::placeAt(const std::string &id) {
    for (const LevelObject &object : _level.objects)
        if (!id.empty() && object.prop("id") == id) {
            placePlayer(object.x * kTileUnits + kTileUnits / 2, (object.y + 1) * kTileUnits);
            return true;
        }
    return false;
}

void World::cancelEnter() {
    if (_outcome == Outcome::kEnter)
        _outcome = Outcome::kPlaying;
    _enter.clear();
    // Left on a wanderer that plays a level, the player would meet it again at once.
    if (isMap() && wanderers())
        _players[0].safeTicks = kRespawnSafeTicks;
}

bool World::dark() const {
    return _level.effects.dark > 0 && std::none_of(_actors.begin(), _actors.end(), [](const Actor &a) {
               return a.alive && a.type == ActorType::kDarkness && !a.on;
           });
}

bool World::wanderers() const {
    return std::any_of(_actors.begin(), _actors.end(),
                       [](const Actor &a) { return a.alive && a.type == ActorType::kWanderer; });
}

std::string World::takeMessage() {
    std::string message;
    message.swap(_message);
    return message;
}

std::vector<Sfx> World::takeSounds() {
    std::vector<Sfx> sounds;
    sounds.swap(_sounds);
    return sounds;
}

bool World::takeCheckpoint() {
    const bool touched = _checkpoint;
    _checkpoint = false;
    return touched;
}

void World::tick(const Controls &in) {
    tick(in, Controls{});
}

void World::tick(const Controls &one, const Controls &two) {
    if (_outcome != Outcome::kPlaying)
        return;
    ++_ticks;
    for (size_t i = 0; i < _actors.size(); ++i)
        if (_actors[i].alive)
            tickActor(i);
    const std::array<Controls, 2> in = {
        _count == 2 ? one
                    : Controls{one.left || two.left, one.right || two.right, one.up || two.up, one.down || two.down,
                               one.jump || two.jump, one.pogo || two.pogo, one.shoot || two.shoot,
                               one.weapon || two.weapon, one.item || two.item, one.nextItem || two.nextItem},
        two};
    for (int i = 0; i < _count; ++i) {
        _who = i;
        if (!_players[size_t(i)].out)
            tickPlayer(in[size_t(i)]);
        _was[size_t(i)] = in[size_t(i)];
    }
    _who = 0;
    if (_count == 2)
        keepTogether();
    if (!_scrolls.empty())
        holdInView();
    // Into the places of those gone, so that a long level's shots don't pile up.
    size_t free = 0;
    for (const Actor &a : _spawned) {
        while (free < _actors.size() && (_actors[free].alive || _actors[free].object >= 0))
            ++free;
        if (free < _actors.size()) {
            // What a piercing shot went through was there before: what comes in its place is hit.
            for (Actor &shot : _actors)
                if (shot.alive && shot.type == ActorType::kShot && !shot.saved.empty())
                    std::erase(shot.saved, uint16_t(free));
            _actors[free] = a;
        } else
            _actors.push_back(a);
    }
    _spawned.clear();
}

const TileInfo &World::tileAt(int tx, int ty) const {
    if (tx < 0 || tx >= _level.width)
        return kWall;
    if (ty < 0 || ty >= _level.height)
        return isMap() ? kWall : kOpen;
    // A shut box is a wall, whatever tile is behind it.
    if (!_blocks.empty() && _blocks[size_t(ty) * size_t(_level.width) + size_t(tx)])
        return kWall;
    const TileInfo &info = _tiles->at(_level.tile(kFrontPlane, tx, ty));
    // A ladder's top, with no more of it above, is a floor from above, as a ledge is; a map's walker climbs nothing.
    if (info.kind == TileKind::kLadder && !(info.solid & side::kTop) && !isMap() &&
        (ty == 0 || _tiles->at(_level.tile(kFrontPlane, tx, ty - 1)).kind != TileKind::kLadder))
        return kLadderTops[info.solid];
    return info;
}

int World::floorBetween(int x, int halfWidth, int from, int to, int *platform, int skip) const {
    if (platform)
        *platform = -1;
    if (to < from)
        return -1;
    int best = -1;
    const int firstRow = from >> 8;
    const int lastRow = to >> 8;
    const int middle = x >> 8;
    for (int ty = firstRow; ty <= lastRow && best < 0; ++ty) {
        const TileInfo &info = tileAt(middle, ty);
        if (info.slope == Slope::kNone || !(info.solid & side::kTop))
            continue;
        const int s = surfaceOf(info, middle, ty, x);
        if (s >= from && s <= to)
            best = s;
    }
    if (best < 0) {
        const int left = (x - halfWidth) >> 8;
        const int right = (x + halfWidth - 1) >> 8;
        for (int ty = firstRow; ty <= lastRow && best < 0; ++ty) {
            const int s = ty * kTileUnits;
            if (s < from || s > to)
                continue;
            for (int tx = left; tx <= right; ++tx) {
                const TileInfo &info = tileAt(tx, ty);
                if ((info.solid & side::kTop) && info.slope == Slope::kNone) {
                    best = s;
                    break;
                }
            }
        }
    }
    if (!platform)
        return best;
    for (const int i : _platforms) {
        const Actor &a = _actors[size_t(i)];
        if (!a.alive || i == skip)
            continue;
        const int top = a.y - a.height;
        if (top < from - kPlatformGrace || top > to || x + halfWidth <= a.x - a.halfWidth ||
            x - halfWidth >= a.x + a.halfWidth)
            continue;
        if (best < 0 || top < best) {
            best = top;
            *platform = i;
        }
    }
    return best;
}

bool World::moveAcross(int &x, int y, int halfWidth, int height, int dx, int margin) const {
    // A crusher's sides stop it as a wall's do, short of the tiles beyond.
    bool solid = false;
    for (const int i : _solids) {
        const Actor &c = _actors[size_t(i)];
        const Box b = c.box();
        if (!c.alive || y - height >= b.bottom || y - margin <= b.top)
            continue;
        if (dx > 0 && x + halfWidth <= b.left && x + halfWidth + dx > b.left) {
            dx = b.left - halfWidth - x;
            solid = true;
        } else if (dx < 0 && x - halfWidth >= b.right && x - halfWidth + dx < b.right) {
            dx = b.right + halfWidth - x;
            solid = true;
        }
    }
    if (dx == 0)
        return solid;
    const int top = (y - height) >> 8;
    const int bottom = (y - 1 - margin) >> 8;
    if (dx > 0) {
        const int edge = x + halfWidth - 1;
        for (int tx = (edge >> 8) + 1; tx <= (edge + dx) >> 8; ++tx)
            for (int ty = top; ty <= bottom; ++ty)
                if (tileAt(tx, ty).solid & side::kLeft) {
                    x = tx * kTileUnits - halfWidth;
                    return true;
                }
    } else {
        const int edge = x - halfWidth;
        for (int tx = (edge >> 8) - 1; tx >= (edge + dx) >> 8; --tx)
            for (int ty = top; ty <= bottom; ++ty)
                if (tileAt(tx, ty).solid & side::kRight) {
                    x = (tx + 1) * kTileUnits + halfWidth;
                    return true;
                }
    }
    x += dx;
    return solid;
}

bool World::moveUp(int x, int &y, int halfWidth, int height, int dy) const {
    const int top = y - height;
    bool solid = false;
    for (const int i : _solids) {
        const Actor &c = _actors[size_t(i)];
        const Box b = c.box();
        if (c.alive && x + halfWidth > b.left && x - halfWidth < b.right && b.bottom <= top && top + dy < b.bottom) {
            dy = b.bottom - top;
            solid = true;
        }
    }
    const int left = (x - halfWidth) >> 8;
    const int right = (x + halfWidth - 1) >> 8;
    for (int ty = (top >> 8) - 1; ty >= (top + dy) >> 8; --ty)
        for (int tx = left; tx <= right; ++tx)
            if (tileAt(tx, ty).solid & side::kBottom) {
                y = (ty + 1) * kTileUnits + height;
                return true;
            }
    y += dy;
    return solid;
}

Tally World::tally() const {
    const Project &project = *_project;
    Tally t;
    t.seconds = int(_ticks / kTicksPerSecond);
    t.par = _level.par;
    if (t.par > 0)
        t.timeBonus = int64_t(std::max(0, t.par - t.seconds)) * project.timeBonus;
    t.secrets = _secrets;
    t.secretsFound = _secretsFound;
    t.secretBonus = int64_t(_secretsFound) * project.secretBonus;
    t.items = _items;
    t.itemsTaken = _itemsTaken;
    t.itemsShown = project.itemsBonus > 0 && _items > 0;
    if (t.itemsShown && _itemsTaken >= _items)
        t.itemsBonus = project.itemsBonus;
    return t;
}

void World::awardBonus() {
    if (_bonusGiven || _outcome != Outcome::kExited)
        return;
    _bonusGiven = true;
    if (const int64_t bonus = tally().total(); bonus > 0)
        addPoints(bonus);
}

const Actor *World::bossIn(const Box &view) const {
    for (const Actor &a : _actors)
        if (a.alive && a.boss && (a.type == ActorType::kDevice ? a.on : a.state != kStunned) && a.box().overlaps(view))
            return &a;
    return nullptr;
}

bool World::zapperLit(const Actor &a) const {
    if (!a.on)
        return false;
    const int on = std::max(1, a.value);
    const int period = on + std::max(0, a.speed);
    const uint64_t delay = uint64_t(std::max(0, a.timer)) % uint64_t(period);
    return (_ticks + uint64_t(period) - delay) % uint64_t(period) < uint64_t(on);
}

Box World::beamBox(const Actor &a) {
    const Box area = a.box();
    // Across a wide area, along a tall one; a few pixels thick.
    if (a.areaW > a.areaH) {
        const int middle = (area.top + area.bottom) / 2;
        return {area.left, middle - 3 * kUnit, area.right, middle + 3 * kUnit};
    }
    return {a.x - 3 * kUnit, area.top, a.x + 3 * kUnit, area.bottom};
}

} // namespace reluva::platformer
