// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What walls set off, and the doors, lifts, floors, crushers and lights
// they start.

#include "engines/strata/game/world.h"

#include "common/random.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace reluva::strata {

namespace {

bool isUse(Trigger t) {
    return t == Trigger::kUseOnce || t == Trigger::kUseRepeat;
}

bool isDoorAction(Action a) {
    return a == Action::kDoor || a == Action::kDoorOpen || a == Action::kDoorClose;
}

Vec2 centre(const Sector &s) {
    return (s.bounds.min + s.bounds.max) * 0.5f;
}

} // namespace

float specialSpeed(const Special &s) {
    if (s.speed > 0)
        return std::min(s.speed, kMaxSpecialSpeed) / float(kTicRate);
    switch (s.action) {
    case Action::kDoor:
    case Action::kDoorOpen:
    case Action::kDoorClose:
        return rules::kDoorSpeed;
    case Action::kLift:
        return rules::kLiftSpeed;
    case Action::kFloorRaise:
    case Action::kFloorLower:
    case Action::kCeilingRaise:
    case Action::kCeilingLower:
    case Action::kStairs:
    case Action::kElevator:
        return rules::kFloorSpeed;
    case Action::kLiftEndless:
        return rules::kLiftSpeed;
    case Action::kCrusher:
        return rules::kCrusherSpeed;
    case Action::kScroll:
        return rules::kScrollSpeed;
    case Action::kPush:
        return rules::kPushSpeed;
    default:
        return 0;
    }
}

int specialWait(const Special &s) {
    if (!takesWait(s.action))
        return 0;
    if (s.wait > 0)
        return std::max(1, int(std::min(s.wait, kMaxSpecialWait) * float(kTicRate) + 0.5f));
    return s.action == Action::kLift || s.action == Action::kLiftEndless ? rules::kLiftWait : rules::kDoorWait;
}

void World::useLines(int player) {
    const Actor &p = _actors[size_t(player)];
    PlayerState &ps = _players[size_t(player)];
    const Vec2 dir = direction(p.angle);
    const Vec2 to = p.pos + dir * rules::kUseRange;

    std::vector<std::pair<float, int>> crossings;
    _level.wallsAlong(p.pos, to, _near);
    for (int wi : _near) {
        const Wall &w = _level.walls[size_t(wi)];
        float t = 0;
        float u = 0;
        if (raySegment(p.pos, dir, _level.start(w), _level.end(w), t, u) && t > 0 && t <= rules::kUseRange)
            crossings.emplace_back(t, wi);
    }
    std::stable_sort(crossings.begin(), crossings.end(),
                     [](const auto &x, const auto &y) { return x.first < y.first; });

    // What the use stops at: a wall with a special, a solid wall, or a closed opening.
    int stopWall = kNone;
    float stopAt = std::numeric_limits<float>::max();
    int sector = p.sector;
    int stopSector = sector;
    for (const auto &[t, wi] : crossings) {
        const Wall &w = _level.walls[size_t(wi)];
        bool closed = !w.twoSided();
        if (!closed) {
            const Sector &f = _level.sectors[size_t(w.front)];
            const Sector &b = _level.sectors[size_t(w.back)];
            closed = std::min(f.ceilZ, b.ceilZ) - std::max(f.floorZ, b.floorZ) <= 0;
        }
        if (isUse(w.special.trigger) || closed) {
            stopWall = wi;
            stopAt = t;
            stopSector = sector;
            break;
        }
        sector = w.other(sector);
    }

    // A terminal, a character or a station in reach, on this side of that wall and at a height the player can reach,
    // is used first: the nearest.
    int used = kNone;
    float nearest = 0;
    for (size_t i = _players.size(); i < _actors.size(); ++i) {
        const Actor &a = _actors[i];
        const ThingDef &d = _catalog[a.def];
        const bool character = d.kind == ThingKind::kCharacter && !(a.flags & actorflag::kCorpse) && a.health > 0;
        if (a.flags & actorflag::kRemoved ||
            !(d.kind == ThingKind::kTerminal || d.kind == ThingKind::kStation || character))
            continue;
        const Vec2 c = a.pos - p.pos;
        const float along = dot(c, dir);
        if (along > 0 && along < rules::kUseRange + d.radius && along - d.radius < stopAt &&
            std::fabs(cross(dir, c)) < d.radius + 4 && a.z < p.z + rules::kPlayerHeight && a.z + d.height > p.z &&
            (used == kNone || along < nearest)) {
            used = int(i);
            nearest = along;
        }
    }
    if (used != kNone) {
        Actor &a = _actors[size_t(used)];
        const ThingKind kind = _catalog[a.def].kind;
        if (kind == ThingKind::kStation) {
            refill(player, used);
            return;
        }
        ps.terminal = std::max(1, a.tag);
        ps.speaker = kNone;
        if (kind == ThingKind::kCharacter) {
            ps.speaker = used;
            a.angle = angleOf(p.pos - a.pos);
            // Talked to, a character's helped: by the first to, the once.
            if (!(a.flags & actorflag::kHelped)) {
                a.flags |= actorflag::kHelped;
                ++ps.helped;
                award(player, rules::kHelpPoints);
            }
        }
        sound(Sound::kMessage, player);
        return;
    }

    if (stopWall == kNone)
        return;
    if (const Trigger t = _level.walls[size_t(stopWall)].special.trigger; isUse(t)) {
        activate(stopWall, player, t, stopSector);
        return;
    }
    sound(Sound::kOof, player);
}

void World::refill(int player, int station) {
    Actor &a = _actors[size_t(station)];
    const ThingDef &d = _catalog[a.def];
    Actor &p = _actors[size_t(player)];
    PlayerState &ps = _players[size_t(player)];
    const bool ammo = d.pickup == Pickup::kAmmo && d.sub >= 0 && d.sub < kAmmoTypes;
    int lack = 0;
    if (d.pickup == Pickup::kHealth)
        lack = std::max(0, rules::kHealthMax - p.health);
    else if (ammo)
        lack = std::max(0, ps.maxAmmo[size_t(d.sub)] - ps.ammo[size_t(d.sub)]);
    std::string name = d.label.substr(0, d.label.find(" ("));
    if (!name.empty())
        name[0] = char(std::tolower(static_cast<unsigned char>(name[0])));
    if (a.health <= 0) {
        tell(player, "The " + name + " is empty.");
        sound(Sound::kNoWay, player);
        return;
    }
    if (lack == 0) {
        tell(player, "You need nothing from the " + name + ".");
        sound(Sound::kNoWay, player);
        return;
    }
    const int given = std::min(lack, a.health);
    if (d.pickup == Pickup::kHealth)
        p.health += given;
    else
        ps.ammo[size_t(d.sub)] += given;
    a.health -= given;
    tell(player, "The " + name + " gave " + std::to_string(given) +
                     (a.health > 0 ? ", and has " + std::to_string(a.health) + " left." : ", and is empty now."));
    sound(Sound::kItem, player);
    if (a.health == 0 && d.see >= 0)
        setState(station, d.see);
}

bool World::isDoorSector(int sector) const {
    if (sector < 0 || sector >= int(_level.sectors.size()))
        return false;
    bool any = false;
    for (int wi : _level.sectors[size_t(sector)].walls) {
        const Wall &w = _level.walls[size_t(wi)];
        if (!w.twoSided() || w.front == w.back)
            continue;
        if (!w.special)
            continue; // a door made before the room beyond it was drawn has no special on that side
        if (!isDoorAction(w.special.action))
            return false;
        any = true;
    }
    return any;
}

int World::doorBeyond(int side, int across) const {
    if (across == kNone || !isDoorSector(side))
        return across;
    // An open door's ceiling is below every neighbour's, as it rises to the lowest of them less 4: that tells
    // it from a closet whose only way in is the door, which looks like a door too. A closed door across is
    // the one to open.
    const Sector &s = _level.sectors[size_t(side)];
    const Sector &a = _level.sectors[size_t(across)];
    return a.ceilZ > a.floorZ && s.ceilZ < a.ceilZ ? side : across;
}

bool World::workSectors(const Special &sp, int tag, int across, int from, bool byHand) {
    bool did = false;
    // With no tag, a special works the sector across the wall; with one, every sector tagged so.
    auto each = [&](auto fn) {
        if (tag == 0) {
            if (across != kNone)
                fn(across);
        } else {
            eachTagged(tag, fn);
        }
    };
    switch (sp.action) {
    case Action::kDoor:
    case Action::kDoorOpen:
    case Action::kDoorClose:
        each([&](int s) { did |= startDoor(s, sp, byHand); });
        break;
    case Action::kLift:
        each([&](int s) { did |= startLift(s, sp); });
        break;
    case Action::kFloorRaise:
    case Action::kFloorLower:
    case Action::kCeilingRaise:
    case Action::kCeilingLower:
        each([&](int s) {
            const Sector &sec = _level.sectors[size_t(s)];
            Mover m;
            m.kind = Mover::kFloor;
            m.sector = s;
            m.ceiling = movesCeiling(sp.action);
            m.speed = specialSpeed(sp);
            const bool up = sp.action == Action::kFloorRaise || sp.action == Action::kCeilingRaise;
            m.target = moverTarget(sp, s);
            m.direction = up ? 1 : -1;
            const float now = m.ceiling ? sec.ceilZ : sec.floorZ;
            if ((up && m.target > now) || (!up && m.target < now))
                if (startMover(m)) {
                    soundAt(Sound::kLift, centre(sec));
                    did = true;
                }
        });
        break;
    case Action::kStairs:
        each([&](int s) { did |= buildStairs(s, sp); });
        break;
    case Action::kLiftEndless:
        each([&](int s) { did |= startEndlessLift(s, sp); });
        break;
    case Action::kLiftStop:
        each([&](int s) { did |= pauseMover(s, Mover::kLiftEndless); });
        break;
    case Action::kCrusherStop:
        each([&](int s) { did |= pauseMover(s, Mover::kCrusher); });
        break;
    case Action::kElevator: {
        // Called from a sector, with no other place: to that sector's floor; the switch in the car has nowhere else.
        each([&](int s) {
            const Sector &sec = _level.sectors[size_t(s)];
            float to = sec.floorZ;
            if (sp.to == MoveTo::kLowest)
                to = std::min(_level.lowestNeighbourFloor(s), sec.floorZ);
            else if (sp.to == MoveTo::kHighest)
                to = _level.highestNeighbourFloor(s);
            else if (from != kNone && from != s)
                to = _level.sectors[size_t(from)].floorZ;
            did |= startElevator(s, sp, to);
        });
        break;
    }
    case Action::kCrusher:
        each([&](int s) {
            const Sector &sec = _level.sectors[size_t(s)];
            if (const int existing = _ceilMover[size_t(s)]; existing != kNone) {
                // Stopped, it goes again from where it is.
                Mover &going = _movers[size_t(existing)];
                if (going.kind == Mover::kCrusher && going.paused) {
                    going.paused = false;
                    did = true;
                }
                return;
            }
            Mover m;
            m.kind = Mover::kCrusher;
            m.sector = s;
            m.ceiling = true;
            m.low = sec.floorZ + 8;
            m.high = sec.ceilZ;
            m.target = m.low;
            m.speed = specialSpeed(sp);
            m.direction = -1;
            did |= startMover(m);
        });
        break;
    case Action::kLightsOn:
    case Action::kLightsOff:
        each([&](int s) {
            const int light =
                sp.action == Action::kLightsOn ? _level.brightestNeighbourLight(s) : _level.darkestNeighbourLight(s);
            _baseLight[size_t(s)] = light;
            _level.sectors[size_t(s)].light = light;
            did = true;
        });
        break;
    default:
        break;
    }
    return did;
}

bool World::activate(int wall, int actor, Trigger how, int sideSector) {
    Wall &w = _level.walls[size_t(wall)];
    const Special &sp = w.special;
    if (!sp)
        return false;
    // Dying starts the map again, so nothing goes off for a dead player: not its body sliding over a walk
    // trigger, a shot of its still flying, or a killed wall's monsters dying after it.
    const bool player = isPlayer(actor);
    if (player && _actors[size_t(actor)].health <= 0)
        return false;
    if (!player && !monstersCan(sp, how))
        return false;
    if (sp.key != KeyColor::kNone && player && how != Trigger::kKilled &&
        !_players[size_t(actor)].keys[size_t(int(sp.key) - 1)]) {
        tell(actor, std::string("You need the ") + keyName(sp.key) + " keycard for this.");
        sound(Sound::kNoWay, actor);
        return false;
    }
    int across = w.twoSided() ? w.other(sideSector) : kNone;
    if (isDoorAction(sp.action))
        across = doorBeyond(sideSector, across);
    bool did = false;
    if (worksSectors(sp.action)) {
        did = workSectors(sp, w.tag, across, sideSector, player && isUse(sp.trigger) && w.tag == 0);
    } else {
        switch (sp.action) {
        case Action::kTeleport:
            if (sideSector == w.front)
                did = teleport(actor, w.tag);
            break;
        case Action::kExit:
            _exit = Exit::kNormal;
            did = true;
            break;
        case Action::kSecretExit:
            _exit = Exit::kSecret;
            did = true;
            break;
        case Action::kPush:
            if (sideSector == w.front)
                did = startPush(wall, sp);
            break;
        case Action::kTravel:
            _exit = Exit::kTravel;
            _travelTo = w.tag;
            did = true;
            break;
        case Action::kMessage:
            // Used, it's the user's to read; set off otherwise, every player's, unless a player crossed it.
            if (isUse(sp.trigger) && player) {
                _players[size_t(actor)].terminal = std::max(1, w.tag);
                sound(Sound::kMessage, actor);
            } else if (w.tag >= 1 && size_t(w.tag) <= _level.info.messages.size()) {
                const std::string &text = _level.info.messages[size_t(w.tag - 1)];
                if (player && how != Trigger::kKilled)
                    tell(actor, text);
                else
                    message(text);
                sound(Sound::kMessage, player ? actor : 0);
            }
            did = true;
            break;
        case Action::kScript:
            did = fireScript(ScriptEvent::kTrigger, w.tag);
            break;
        default:
            return false;
        }
    }
    if (!did)
        return false;
    if (isUse(sp.trigger) || how == Trigger::kShoot)
        switchTexture(wall, sideSector, repeats(sp.trigger));
    if (!repeats(sp.trigger))
        w.special = {};
    return true;
}

bool World::preview(int wall, int side) {
    const Special &sp = _level.walls[size_t(wall)].special;
    if (!sp || !(worksSectors(sp.action) || sp.action == Action::kPush) || _players.empty())
        return false;
    _players[0].keys.fill(true);
    return activate(wall, 0, sp.trigger, side);
}

int World::previewSector(int sector, bool &found) {
    found = false;
    const int tag = _level.sectors[size_t(sector)].tag;
    for (const bool tagged : {false, true})
        for (size_t i = 0; i < _level.walls.size(); ++i) {
            const Wall &w = _level.walls[i];
            if (!worksSectors(w.special.action))
                continue;
            int side = kNone;
            if (!tagged && w.tag == 0 && w.twoSided() && (w.front == sector || w.back == sector)) {
                side = w.other(sector);
                // Used from a door that's closed, a door special works the door, not the room beyond.
                if (isDoorAction(w.special.action) && doorBeyond(side, sector) != sector)
                    continue;
            } else if (tagged && w.tag != 0 && w.tag == tag) {
                side = w.front;
            } else {
                continue;
            }
            found = true;
            if (preview(int(i), side))
                return int(i);
        }
    return kNone;
}

void World::tickMoving() {
    ++_time;
    tickMovers();
    tickPushes();
}

bool World::moving() const {
    return !_pushes.empty() ||
           std::any_of(_movers.begin(), _movers.end(), [](const Mover &m) { return !m.done && !m.paused; });
}

void World::fireDeaths() {
    // Set off for the living: by the first player alive, so a dead one doesn't hold it back.
    int by = 0;
    for (int i = 0; i < players(); ++i)
        if (_actors[size_t(i)].health > 0) {
            by = i;
            break;
        }
    // What these set off can kill more, a teleport's telefrag: their tags join the end.
    for (size_t i = 0; i < _deaths.size(); ++i) {
        fireScript(ScriptEvent::kKilled, _deaths[i]);
        for (size_t wi = 0; wi < _level.walls.size(); ++wi) {
            Wall &w = _level.walls[wi];
            if (w.special.trigger != Trigger::kKilled || w.tag != _deaths[i])
                continue;
            activate(int(wi), by, Trigger::kKilled, w.front);
            // Used up even if it did nothing, a door already open: its monsters can't die again.
            w.special = {};
        }
    }
    _deaths.clear();
}

float World::moverTarget(const Special &sp, int s) const {
    const Sector &sec = _level.sectors[size_t(s)];
    const bool ceiling = movesCeiling(sp.action);
    const bool up = sp.action == Action::kFloorRaise || sp.action == Action::kCeilingRaise;
    MoveTo to = sp.to;
    if (to == MoveTo::kOwn || !validMoveTo(sp.action, to))
        to = sp.action == Action::kFloorRaise   ? MoveTo::kNext
             : sp.action == Action::kFloorLower ? MoveTo::kLowest
             : up                               ? MoveTo::kHighest
                                                : MoveTo::kFloor;
    const float now = ceiling ? sec.ceilZ : sec.floorZ;
    float z = now;
    switch (to) {
    case MoveTo::kLowest:
        z = ceiling ? _level.lowestNeighbourCeiling(s) : _level.lowestNeighbourFloor(s);
        break;
    case MoveTo::kHighest:
        z = ceiling ? _level.highestNeighbourCeiling(s) : _level.highestNeighbourFloor(s);
        break;
    case MoveTo::kNext:
        z = _level.nextNeighbourHeight(s, ceiling, up);
        break;
    case MoveTo::kBy:
        z = now + std::clamp(sp.by, 0.0f, kMaxSpecialBy) * (up ? 1.0f : -1.0f);
        break;
    case MoveTo::kFloor:
        z = sec.floorZ;
        break;
    case MoveTo::kCeiling:
        z = sec.ceilZ;
        break;
    case MoveTo::kOwn:
    case MoveTo::kCount:
        break;
    }
    // Never through the other plane: a floor stops at its ceiling, a ceiling at its floor.
    return ceiling ? std::max(z, sec.floorZ) : std::min(z, sec.ceilZ);
}

bool World::startMover(const Mover &m) {
    std::vector<int> &slot = m.ceiling ? _ceilMover : _floorMover;
    if (slot[size_t(m.sector)] != kNone)
        return false;
    // An elevator moves both planes, so nothing else may move either.
    if (m.kind == Mover::kElevator) {
        if (_ceilMover[size_t(m.sector)] != kNone)
            return false;
        _ceilMover[size_t(m.sector)] = int(_movers.size());
    }
    slot[size_t(m.sector)] = int(_movers.size());
    _movers.push_back(m);
    return true;
}

bool World::startEndlessLift(int sector, const Special &sp) {
    if (const int existing = _floorMover[size_t(sector)]; existing != kNone) {
        Mover &going = _movers[size_t(existing)];
        if (going.kind != Mover::kLiftEndless || !going.paused)
            return false;
        going.paused = false;
        soundAt(Sound::kLift, centre(_level.sectors[size_t(sector)]));
        return true;
    }
    const Sector &sec = _level.sectors[size_t(sector)];
    Mover m;
    m.kind = Mover::kLiftEndless;
    m.sector = sector;
    m.low = std::min(_level.lowestNeighbourFloor(sector), sec.floorZ);
    m.high = std::max(_level.highestNeighbourFloor(sector), sec.floorZ);
    if (m.high - m.low < 0.5f)
        return false;
    m.speed = specialSpeed(sp);
    m.hold = specialWait(sp);
    // Down first, unless it's at the bottom already.
    m.direction = sec.floorZ > m.low + 0.5f ? -1 : 1;
    m.target = m.direction < 0 ? m.low : m.high;
    if (!startMover(m))
        return false;
    soundAt(Sound::kLift, centre(sec));
    return true;
}

bool World::pauseMover(int sector, Mover::Kind kind) {
    const int at = (kind == Mover::kCrusher ? _ceilMover : _floorMover)[size_t(sector)];
    if (at == kNone)
        return false;
    Mover &m = _movers[size_t(at)];
    if (m.kind != kind || m.paused || m.done)
        return false;
    m.paused = true;
    soundAt(Sound::kLiftStop, centre(_level.sectors[size_t(sector)]));
    return true;
}

bool World::buildStairs(int start, const Special &sp) {
    const float step = sp.to == MoveTo::kBy ? std::clamp(sp.by, 1.0f, kMaxSpecialBy) : kStairStep;
    const int texture = _level.sectors[size_t(start)].floorTex;
    std::vector<char> stepped(_level.sectors.size(), 0);
    float z = _level.sectors[size_t(start)].floorZ;
    bool did = false;
    // One sector after another, each the first in its wall list with the texture not stepped yet: a chain,
    // never a fork, so the stairs rise as drawn.
    for (int s = start; s != kNone;) {
        stepped[size_t(s)] = 1;
        z += step;
        const Sector &sec = _level.sectors[size_t(s)];
        if (_floorMover[size_t(s)] != kNone)
            break;
        if (z > sec.floorZ) {
            Mover m;
            m.kind = Mover::kFloor;
            m.sector = s;
            m.speed = specialSpeed(sp);
            m.target = std::min(z, sec.ceilZ);
            m.direction = 1;
            if (m.target > sec.floorZ && startMover(m))
                did = true;
        }
        int next = kNone;
        for (int wi : sec.walls) {
            const int other = _level.walls[size_t(wi)].other(s);
            if (other != kNone && !stepped[size_t(other)] && _level.sectors[size_t(other)].floorTex == texture) {
                next = other;
                break;
            }
        }
        s = next;
    }
    if (did)
        soundAt(Sound::kLift, centre(_level.sectors[size_t(start)]));
    return did;
}

bool World::startElevator(int sector, const Special &sp, float to) {
    const Sector &sec = _level.sectors[size_t(sector)];
    if (std::fabs(to - sec.floorZ) < 0.5f)
        return false;
    Mover m;
    m.kind = Mover::kElevator;
    m.sector = sector;
    m.speed = specialSpeed(sp);
    m.target = to;
    m.direction = to > sec.floorZ ? 1 : -1;
    if (!startMover(m))
        return false;
    soundAt(Sound::kLift, centre(sec));
    return true;
}

bool World::startDoor(int sector, const Special &sp, bool manual) {
    Sector &sec = _level.sectors[size_t(sector)];
    if (const int existing = _ceilMover[size_t(sector)]; existing != kNone) {
        Mover &m = _movers[size_t(existing)];
        if (m.kind != Mover::kDoor || m.done)
            return false;
        if (m.direction < 0) {
            // Closing on someone's say: open again.
            m.direction = 1;
            m.target = m.high;
            soundAt(Sound::kDoorOpen, centre(sec));
            return true;
        }
        if (manual) {
            // Open, or opening: the player wants it shut now.
            m.direction = -1;
            m.target = m.low;
            soundAt(Sound::kDoorClose, centre(sec));
            return true;
        }
        return false;
    }
    Mover m;
    m.sector = sector;
    m.ceiling = true;
    m.low = sec.floorZ;
    m.high = std::max(m.low, _level.lowestNeighbourCeiling(sector) - 4);
    m.speed = specialSpeed(sp);
    m.hold = specialWait(sp);
    switch (sp.action) {
    case Action::kDoorClose:
        if (sec.ceilZ <= m.low)
            return false;
        m.kind = Mover::kDoorClose;
        m.direction = -1;
        m.target = m.low;
        soundAt(Sound::kDoorClose, centre(sec));
        break;
    case Action::kDoorOpen:
        if (sec.ceilZ >= m.high)
            return false;
        m.kind = Mover::kDoorOpen;
        m.direction = 1;
        m.target = m.high;
        soundAt(Sound::kDoorOpen, centre(sec));
        break;
    default:
        m.kind = Mover::kDoor;
        m.direction = 1;
        m.target = m.high;
        soundAt(Sound::kDoorOpen, centre(sec));
        break;
    }
    return startMover(m);
}

bool World::startLift(int sector, const Special &sp) {
    const Sector &sec = _level.sectors[size_t(sector)];
    Mover m;
    m.kind = Mover::kLift;
    m.sector = sector;
    m.low = std::min(_level.lowestNeighbourFloor(sector), sec.floorZ);
    m.high = sec.floorZ;
    m.target = m.low;
    m.speed = specialSpeed(sp);
    m.hold = specialWait(sp);
    m.direction = -1;
    if (m.low >= m.high - 0.5f)
        return false;
    if (!startMover(m))
        return false;
    soundAt(Sound::kLift, centre(sec));
    return true;
}

bool World::teleport(int actor, int tag) {
    const auto dest = std::find_if(_level.things.begin(), _level.things.end(),
                                   [&](const Thing &t) { return t.type == "teleport_dest" && t.tag == tag; });
    if (dest == _level.things.end())
        return false;
    const int sector = _level.sectorAt(dest->pos);
    if (sector == kNone)
        return false;
    Actor &a = _actors[size_t(actor)];
    // Whatever stands where it lands dies: a telefrag.
    telefrag(actor, dest->pos);
    const Vec2 from = a.pos;
    const float fromZ = a.z;
    a.pos = a.prevPos = dest->pos;
    a.angle = radians(dest->angle);
    a.vel = {};
    a.velZ = 0;
    a.sector = sector;
    heightsAt(a, a.pos, a.floorZ, a.ceilZ);
    a.z = a.prevZ = a.floorZ;
    a.flags |= actorflag::kOnFloor;
    ++_teleports;
    spawn(_defFog, from, fromZ, 0);
    spawn(_defFog, dest->pos + direction(a.angle) * 20, a.z, 0);
    soundAt(Sound::kTeleport, from);
    soundAt(Sound::kTeleport, dest->pos);
    if (isPlayer(actor)) {
        _players[size_t(actor)].viewHeight = rules::kViewHeight;
        enterSector(actor, sector);
    }
    return true;
}

void World::switchTexture(int wall, int sideSector, bool repeat) {
    Wall &w = _level.walls[size_t(wall)];
    Side &side = w.sideFacing(sideSector);
    bool changed = false;
    for (int *t : {&side.upper, &side.middle, &side.lower}) {
        if (*t == kNone)
            continue;
        const std::string &name = _textures.name(*t);
        std::string other;
        if (name.size() > 4 && name.ends_with("_OFF"))
            other = name.substr(0, name.size() - 4) + "_ON";
        else if (name.size() > 3 && name.ends_with("_ON"))
            other = name.substr(0, name.size() - 3) + "_OFF";
        if (const int k = other.empty() ? kNone : _textures.find(other); k != kNone) {
            *t = k;
            changed = true;
        }
    }
    if (!changed)
        return;
    soundAt(Sound::kSwitch, (_level.start(w) + _level.end(w)) * 0.5f);
    if (repeat)
        _switchBacks.push_back({wall, sideSector, rules::kSwitchBackTics});
}

void World::enterSector(int player, int sector) {
    // A dead player's body still slides, but finds nothing.
    if (sector == kNone || _actors[size_t(player)].health <= 0)
        return;
    Sector &s = _level.sectors[size_t(sector)];
    if ((s.flags & sectorflag::kSecret) && !(s.flags & sectorflag::kSecretFound)) {
        s.flags |= sectorflag::kSecretFound;
        ++_players[size_t(player)].secrets;
        tell(player, "You found a secret area!");
        sound(Sound::kSecret, player);
    }
    if (s.tag != 0)
        fireScript(ScriptEvent::kEnter, s.tag);
}

bool World::routePasses(const Wall &w, int from, bool flying) const {
    if (!w.twoSided() || (w.flags & (wallflag::kImpassable | wallflag::kBlockMonsters)) || w.health > 0)
        return false;
    const Sector &a = _level.sectors[size_t(from)];
    const Sector &b = _level.sectors[size_t(w.other(from))];
    if (!flying && b.floorZ - a.floorZ > rules::kStepHeight)
        return false;
    // A closed door passes if a monster can open it by walking into it (tryOpenDoor's door).
    const Special &sp = w.special;
    const bool door = sp && sp.action == Action::kDoor && sp.key == KeyColor::kNone && isUse(sp.trigger);
    return door || std::min(a.ceilZ, b.ceilZ) > std::max(a.floorZ, b.floorZ);
}

void World::tryOpenDoor(int actor) {
    const Actor &a = _actors[size_t(actor)];
    const float reach = _catalog[a.def].radius + 8;
    _level.wallsNear(a.pos, reach, _near);
    const std::vector<int> near = _near;
    for (int wi : near) {
        const Wall &w = _level.walls[size_t(wi)];
        const Special &sp = w.special;
        // A door is a two-sided wall; another special a monster may use can be a switch on a one-sided one.
        if (!sp || (!w.twoSided() && !sp.monsters) || distanceToSegment(a.pos, _level.start(w), _level.end(w)) >= reach)
            continue;
        if (isUse(sp.trigger) && monstersCan(sp, sp.trigger)) {
            activate(wi, actor, sp.trigger, a.sector);
            return;
        }
    }
}

bool World::touchesSector(const Actor &a, int sector) const {
    if (a.sector == sector)
        return true;
    const float radius = _catalog[a.def].radius;
    const Sector &s = _level.sectors[size_t(sector)];
    if (!s.bounds.contains(a.pos, radius))
        return false;
    for (int wi : s.walls) {
        const Wall &w = _level.walls[size_t(wi)];
        if (distanceToSegment(a.pos, _level.start(w), _level.end(w)) < radius)
            return true;
    }
    return false;
}

bool World::fitsAfterSectorMove(int sector, bool ceiling, float newHeight, bool crush, bool both) {
    Sector &sec = _level.sectors[size_t(sector)];
    float &plane = ceiling ? sec.ceilZ : sec.floorZ;
    float &other = ceiling ? sec.floorZ : sec.ceilZ;
    const float old = plane;
    const float oldOther = other;
    // What passes through the sector's openings, for routes, before and after.
    const auto passes = [&] {
        std::vector<char> out;
        if (!_routes.empty())
            for (int wi : sec.walls) {
                const Wall &w = _level.walls[size_t(wi)];
                if (w.twoSided())
                    for (const bool flying : {false, true})
                        out.insert(out.end(),
                                   {char(routePasses(w, w.front, flying)), char(routePasses(w, w.back, flying))});
            }
        return out;
    };
    const std::vector<char> before = passes();
    plane = newHeight;
    if (both)
        other += newHeight - old;
    struct Moved {
        int actor;
        float floorZ;
        float ceilZ;
        float z;
    };
    std::vector<Moved> moved;
    bool fits = true;
    for (size_t i = 0; i < _actors.size(); ++i) {
        const Actor &a = _actors[i];
        const ThingDef &d = _catalog[a.def];
        if (a.flags & actorflag::kRemoved || d.kind == ThingKind::kEffect || !touchesSector(a, sector))
            continue;
        Moved m{int(i), 0, 0, a.z};
        heightsAt(a, a.pos, m.floorZ, m.ceilZ);
        const bool standing = a.z <= a.floorZ + 0.5f;
        const bool flying = (d.flags & defflag::kFlying) && !(a.flags & actorflag::kCorpse) && i != 0;
        if (standing && !flying)
            m.z = m.floorZ;
        else
            m.z = std::max(a.z, m.floorZ);
        const bool solid = (d.flags & defflag::kSolid) && !(a.flags & actorflag::kCorpse);
        const float height = heightOf(a);
        if (m.z + height > m.ceilZ) {
            if (solid) {
                fits = false;
                if (crush && _time % 4 == 0)
                    damage(int(i), kNone, kNone, 10);
                continue;
            }
            m.z = std::max(m.floorZ, m.ceilZ - height);
        }
        moved.push_back(m);
    }
    if (!fits) {
        plane = old;
        other = oldOther;
        return false;
    }
    for (const Moved &m : moved) {
        Actor &a = _actors[size_t(m.actor)];
        a.floorZ = m.floorZ;
        a.ceilZ = m.ceilZ;
        a.z = m.z;
        if (a.z <= a.floorZ)
            a.flags |= actorflag::kOnFloor;
    }
    if (passes() != before)
        _routes.clear();
    return true;
}

void World::tickMovers() {
    for (Mover &m : _movers) {
        if (m.done || m.paused)
            continue;
        const Sector &sec = _level.sectors[size_t(m.sector)];
        if (m.direction == 0) {
            if (--m.wait > 0)
                continue;
            if (m.kind == Mover::kDoor) {
                m.direction = -1;
                m.target = m.low;
                soundAt(Sound::kDoorClose, centre(sec));
            } else if (m.kind == Mover::kLiftEndless && sec.floorZ > m.low + 0.5f) {
                m.direction = -1;
                m.target = m.low;
                soundAt(Sound::kLift, centre(sec));
            } else {
                m.direction = 1;
                m.target = m.high;
                soundAt(Sound::kLift, centre(sec));
            }
            continue;
        }
        const float now = m.ceiling ? sec.ceilZ : sec.floorZ;
        float next = now + m.speed * float(m.direction);
        bool arrived = false;
        if ((m.direction > 0 && next >= m.target) || (m.direction < 0 && next <= m.target)) {
            next = m.target;
            arrived = true;
        }
        if (!fitsAfterSectorMove(m.sector, m.ceiling, next, m.kind == Mover::kCrusher, m.kind == Mover::kElevator)) {
            if (m.kind == Mover::kDoor && m.direction < 0) {
                m.direction = 1;
                m.target = m.high;
                soundAt(Sound::kDoorOpen, centre(sec));
            } else if ((m.kind == Mover::kLift || m.kind == Mover::kLiftEndless) && m.direction > 0) {
                m.direction = -1;
                m.target = m.low;
            }
            continue;
        }
        if (!arrived)
            continue;
        switch (m.kind) {
        case Mover::kDoor:
            if (m.direction > 0) {
                m.direction = 0;
                m.wait = m.hold;
            } else {
                m.done = true;
            }
            break;
        case Mover::kLift:
            soundAt(Sound::kLiftStop, centre(sec));
            if (m.direction < 0) {
                m.direction = 0;
                m.wait = m.hold;
            } else {
                m.done = true;
            }
            break;
        case Mover::kCrusher:
            m.direction = -m.direction;
            m.target = m.direction < 0 ? m.low : m.high;
            break;
        case Mover::kFloor:
        case Mover::kElevator:
            soundAt(Sound::kLiftStop, centre(sec));
            m.done = true;
            break;
        case Mover::kLiftEndless:
            soundAt(Sound::kLiftStop, centre(sec));
            m.direction = 0;
            m.wait = m.hold;
            break;
        case Mover::kDoorOpen:
        case Mover::kDoorClose:
            m.done = true;
            break;
        }
    }
    // Finished ones go, and the sectors' slots are numbered again.
    std::erase_if(_movers, [](const Mover &m) { return m.done; });
    std::fill(_floorMover.begin(), _floorMover.end(), kNone);
    std::fill(_ceilMover.begin(), _ceilMover.end(), kNone);
    for (size_t i = 0; i < _movers.size(); ++i) {
        (_movers[i].ceiling ? _ceilMover : _floorMover)[size_t(_movers[i].sector)] = int(i);
        if (_movers[i].kind == Mover::kElevator)
            _ceilMover[size_t(_movers[i].sector)] = int(i);
    }
}

bool World::startPush(int wall, const Special &sp) {
    std::vector<int> corners;
    if (!_level.freeBlock(wall, corners))
        return false;
    for (const Push &p : _pushes)
        for (const int c : p.corners)
            if (std::find(corners.begin(), corners.end(), c) != corners.end())
                return false;
    // Back from the face pushed: its front, where the pusher is, is on its left.
    const Wall &w = _level.walls[size_t(wall)];
    const Vec2 along = _level.end(w) - _level.start(w);
    const float len = length(along);
    if (len <= 0)
        return false;
    const Vec2 back{along.y / len, -along.x / len};
    const float most = sp.to == MoveTo::kBy && sp.by >= 1 ? std::min(sp.by, kMaxSpecialBy) : kPushDistance;
    const float slide = _level.blockSlide(corners, back, most);
    if (slide <= 0)
        return false;
    Push p;
    p.corners = std::move(corners);
    p.step = back * specialSpeed(sp);
    p.left = slide;
    Vec2 middle;
    for (const int c : p.corners)
        middle += _level.vertices[size_t(c)];
    soundAt(Sound::kLift, middle * (1.0f / float(p.corners.size())));
    _pushes.push_back(std::move(p));
    return true;
}

bool World::blockHitsActor(const std::vector<int> &corners) const {
    const std::vector<Vec2> &v = _level.vertices;
    for (const Actor &a : _actors) {
        if (a.flags & (actorflag::kRemoved | actorflag::kCorpse) || !(_catalog[a.def].flags & defflag::kSolid))
            continue;
        const float r = _catalog[a.def].radius;
        bool inside = false;
        for (size_t i = 0, j = corners.size() - 1; i < corners.size(); j = i++) {
            const Vec2 p = v[size_t(corners[i])];
            const Vec2 q = v[size_t(corners[j])];
            if (distanceToSegment(a.pos, p, q) < r)
                return true;
            if ((p.y > a.pos.y) != (q.y > a.pos.y) && a.pos.x < (q.x - p.x) * (a.pos.y - p.y) / (q.y - p.y) + p.x)
                inside = !inside;
        }
        if (inside)
            return true;
    }
    return false;
}

void World::tickPushes() {
    if (_pushes.empty())
        return;
    for (Push &p : _pushes) {
        const float go = std::min(p.left, length(p.step));
        const Vec2 move = p.step * (go / length(p.step));
        for (const int c : p.corners)
            _level.vertices[size_t(c)] += move;
        // Something in the way holds it, as a lift waits: it goes on once it's clear.
        if (blockHitsActor(p.corners)) {
            for (const int c : p.corners)
                _level.vertices[size_t(c)] -= move;
            continue;
        }
        p.left -= go;
    }
    _level.rebuild();
    std::erase_if(_pushes, [](const Push &p) { return p.left <= 0; });
}

void World::tickSectors() {
    for (size_t s = 0; s < _level.sectors.size(); ++s) {
        Sector &sec = _level.sectors[s];
        const int base = _baseLight[s];
        const int dim = _dimLight[s];
        switch (sec.lightFx) {
        case LightFx::kNone:
        case LightFx::kCount:
            break;
        case LightFx::kFlicker:
            // Drawn steady or not, so the draws after it are the same.
            if (random::below(_rng, 100) < 9)
                sec.light = sec.light == base ? dim : base;
            if (steadyLights)
                sec.light = base;
            break;
        case LightFx::kStrobe:
            sec.light = steadyLights || (_time + uint32_t(s) * 7) % 60 < 6 ? base : dim;
            break;
        case LightFx::kStrobeSlow:
            sec.light = steadyLights || (_time + uint32_t(s) * 7) % 120 < 12 ? base : dim;
            break;
        case LightFx::kGlow: {
            const float t = float(_time % 120) / 60.0f;
            const float f = t < 1 ? t : 2 - t;
            sec.light = dim + int(float(base - dim) * f);
            break;
        }
        }
    }
    for (size_t w = 0; w < _scrollSpeed.size(); ++w)
        if (_scrollSpeed[w] != 0) {
            float &x = _level.walls[w].frontSide.offsetX;
            x = std::fmod(x + _scrollSpeed[w], 4096.0f);
        }
    for (SwitchBack &b : _switchBacks)
        if (--b.ticks == 0)
            switchTexture(b.wall, b.sideSector, false);
    std::erase_if(_switchBacks, [](const SwitchBack &b) { return b.ticks <= 0; });
}

} // namespace reluva::strata
