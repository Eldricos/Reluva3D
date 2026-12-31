// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/game/world.h"

#include "common/maths.h"
#include "common/random.h"
#include "common/serializer.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <initializer_list>

namespace reluva::strata {

namespace {

constexpr const char *kSkillNames[kSkills] = {"Trainee",  "Easy going", "Standard issue",
                                              "Hardened", "Relentless", "Merciless"};

} // namespace

const char *skillName(int skill) {
    return kSkillNames[std::clamp(skill, 0, kSkills - 1)];
}

uint32_t skillFlag(int skill) {
    return skill <= kEasy ? thingflag::kEasy : skill == kStandard ? thingflag::kMedium : thingflag::kHard;
}

bool doublesAmmo(int skill) {
    return skill == kTrainee || skill >= kRelentless;
}

std::string playerStartType(int player) {
    return "player" + std::to_string(player + 1);
}

bool isPlaceType(std::string_view type) {
    if (type == "teleport_dest" || type == kDeathmatchStart)
        return true;
    for (int i = 0; i < kMaxPlayers; ++i)
        if (type == playerStartType(i))
            return true;
    return false;
}

std::string playerName(int player) {
    return "Player " + std::to_string(player + 1);
}

std::string World::nameOf(int player) const {
    if (player >= 0 && size_t(player) < _names.size() && !_names[size_t(player)].empty())
        return _names[size_t(player)];
    return playerName(player);
}

World::World(Level &level, const ThingCatalog &catalog, const TextureSet &textures, int skill,
             const Inventory &inventory, uint32_t seed)
    : World(level, catalog, textures, skill, GameRules{}, {inventory}, seed) {
}

World::World(Level &level, const ThingCatalog &catalog, const TextureSet &textures, int skill, const GameRules &rules,
             const std::vector<Inventory> &inventories, uint32_t seed)
    : _level(level), _catalog(catalog), _textures(textures), _skill(std::clamp(skill, 0, kSkills - 1)), _rules(rules) {
    _rng.state = seed ? seed : 1;
    _rules.players = _rules.mode == PlayMode::kSingle ? 1 : std::clamp(_rules.players, 1, kMaxPlayers);
    _rules.fragLimit = std::max(0, _rules.fragLimit);
    _rules.timeLimit = std::max(0, _rules.timeLimit);
    const size_t sectors = level.sectors.size();
    _floorMover.assign(sectors, kNone);
    _ceilMover.assign(sectors, kNone);
    _noise.assign(sectors, 0);
    _noiseFrom.assign(sectors, {});
    _noiseBy.assign(sectors, 0);
    _baseLight.resize(sectors);
    _dimLight.resize(sectors);
    for (size_t s = 0; s < sectors; ++s) {
        const int light = level.sectors[s].light;
        _baseLight[s] = light;
        // A light effect falls to the darkest light beside it, or well below its own if none is darker.
        const int dim = std::min(level.darkestNeighbourLight(int(s)), light);
        _dimLight[s] = dim > light - 32 ? std::max(0, light - 96) : dim;
        if (level.sectors[s].flags & sectorflag::kSecret)
            ++_totalSecrets;
    }
    _scrollSpeed.assign(level.walls.size(), 0);
    for (size_t w = 0; w < level.walls.size(); ++w) {
        if (level.walls[w].special.action == Action::kScroll)
            _scrollSpeed[w] = specialSpeed(level.walls[w].special);
        // Only an opening breaks: a solid wall has nothing behind it to open onto.
        Wall &wall = _level.walls[w];
        wall.health = wall.twoSided() ? wall.strength : 0;
    }

    _defPlayer = catalog.find("player1");
    _defPuff = catalog.find("puff");
    _defBlood = catalog.find("blood");
    _defFog = catalog.find("telefog");

    // The players first, so player i is actor i whatever the map's order.
    _players.resize(size_t(_rules.players));
    _actors.resize(_players.size());
    for (int i = 0; i < players(); ++i) {
        placeAtStart(i);
        carry(size_t(i) < inventories.size() ? inventories[size_t(i)] : Inventory(), i);
    }

    const uint32_t bit = skillFlag(_skill);
    const bool monsters = _rules.mode != PlayMode::kDeathmatch || _rules.monsters;
    for (const Thing &t : level.things) {
        if (isPlaceType(t.type) || !(t.flags & bit))
            continue;
        const int def = catalog.find(t.type);
        if (def < 0)
            continue;
        const ThingDef &d = catalog[def];
        if (d.kind == ThingKind::kPlayerStart || d.kind == ThingKind::kTeleportDest ||
            (d.kind == ThingKind::kMonster && !monsters))
            continue;
        const int i = spawn(def, t.pos, rules::kOnFloor, radians(t.angle));
        Actor &a = _actors[size_t(i)];
        a.tag = t.tag;
        a.home = t.pos;
        a.homeAngle = radians(t.angle);
        if (t.flags & thingflag::kAmbush)
            a.flags |= actorflag::kAmbush;
        if (d.flags & defflag::kCountKill)
            ++_totalKills;
        if (d.flags & defflag::kCountItem)
            ++_totalItems;
        if (d.kind == ThingKind::kCharacter)
            ++_totalPeople;
    }
    if (!level.script.empty()) {
        if (const auto e = compileScript(level.script, catalog, _script)) {
            _scriptError = "Line " + std::to_string(e->line) + ": " + e->message + ".";
            message("This map's script is off. " + _scriptError);
        }
        _variables.assign(_script.variables.size(), 0);
        fireScript(ScriptEvent::kStart, 0);
    }
    for (int i = 0; i < players(); ++i)
        enterSector(i, _actors[size_t(i)].sector);
    keepPrevious();
}

float World::heightOf(const Actor &a) const {
    return (a.flags & actorflag::kCrouched) ? rules::kCrouchHeight : _catalog[a.def].height;
}

float World::shotZ(const Actor &player) const {
    // Not by the eye as drawn, which eases after a landing: by where it's going.
    return player.z + ((player.flags & actorflag::kCrouched) ? rules::kCrouchViewHeight : rules::kViewHeight) - 6;
}

int World::spawn(int def, Vec2 pos, float z, float angle) {
    size_t slot = _actors.size();
    for (size_t i = _players.size(); i < _actors.size(); ++i)
        if (_actors[i].flags & actorflag::kRemoved) {
            slot = i;
            break;
        }
    if (slot == _actors.size())
        _actors.emplace_back();
    initActor(slot, def, pos, z, angle);
    return int(slot);
}

void World::initActor(size_t slot, int def, Vec2 pos, float z, float angle) {
    Actor &a = _actors[slot];
    a = Actor();
    const ThingDef &d = _catalog[def];
    a.def = def;
    a.pos = a.prevPos = pos;
    a.home = pos;
    a.angle = a.homeAngle = angle;
    a.health = d.health;
    a.moveDir = 8;
    a.reaction = _skill >= kRelentless ? 0 : rules::kReactionTics;
    a.sector = _level.sectorAt(pos);
    heightsAt(a, pos, a.floorZ, a.ceilZ);
    if (z == rules::kOnFloor)
        a.z = d.flags & defflag::kHanging ? a.ceilZ - d.height : a.floorZ;
    else
        a.z = z;
    a.prevZ = a.z;
    if (a.z <= a.floorZ)
        a.flags |= actorflag::kOnFloor;
    if (d.spawn >= 0)
        setState(int(slot), d.spawn);
}

void World::placeAtStart(int player) {
    const auto first = [&](std::string_view type) {
        return std::find_if(_level.things.begin(), _level.things.end(), [&](const Thing &t) { return t.type == type; });
    };
    const auto none = _level.things.end();
    auto start = first(playerStartType(player));
    // A deathmatch starts and brings back its players at a deathmatch start, drawn at random: the first after it
    // with room, or that one if none has.
    std::vector<const Thing *> spots;
    if (_rules.mode == PlayMode::kDeathmatch)
        for (const Thing &t : _level.things)
            if (t.type == kDeathmatchStart && _level.sectorAt(t.pos) != kNone)
                spots.push_back(&t);
    Vec2 pos;
    float angle = 0;
    bool near = false;
    if (!spots.empty()) {
        const size_t drawn = random::below(_rng, uint32_t(spots.size()));
        const Thing *chosen = spots[drawn];
        initActor(size_t(player), _defPlayer, chosen->pos, rules::kOnFloor, 0);
        for (size_t k = 0; k < spots.size(); ++k) {
            const Thing *t = spots[(drawn + k) % spots.size()];
            if (roomNear(player, t->pos) == t->pos) {
                chosen = t;
                break;
            }
        }
        pos = chosen->pos;
        angle = radians(chosen->angle);
    } else {
        if (start == none) {
            start = first(playerStartType(0));
            near = true;
        }
        if (start != none) {
            pos = start->pos;
            angle = radians(start->angle);
        } else if (!_level.sectors.empty()) {
            pos = (_level.sectors[0].bounds.min + _level.sectors[0].bounds.max) * 0.5f;
        }
    }
    initActor(size_t(player), _defPlayer, pos, rules::kOnFloor, angle);
    // Another's start, or one a player stands on: beside it.
    if (near || players() > 1) {
        const Vec2 room = roomNear(player, pos);
        if (room != pos)
            initActor(size_t(player), _defPlayer, room, rules::kOnFloor, angle);
    }
    _actors[size_t(player)].tag = player;
}

Vec2 World::roomNear(int player, Vec2 at) const {
    const Actor &a = _actors[size_t(player)];
    const float radius = _catalog[a.def].radius;
    const auto free = [&](Vec2 p) {
        float floorZ = 0;
        float ceilZ = 0;
        if (!positionFits(player, p, floorZ, ceilZ, false))
            return false;
        for (size_t i = 0; i < _actors.size(); ++i) {
            const Actor &o = _actors[i];
            const ThingDef &od = _catalog[o.def];
            if (int(i) != player && !(o.flags & (actorflag::kRemoved | actorflag::kCorpse)) &&
                (od.flags & defflag::kSolid) && length(o.pos - p) < radius + od.radius)
                return false;
        }
        return true;
    };
    if (free(at))
        return at;
    for (const float r : {radius * 2.5f, radius * 5, radius * 7.5f})
        for (int k = 0; k < 8; ++k) {
            const Vec2 p = at + direction(float(k) * kPi / 4) * r;
            if (free(p))
                return p;
        }
    return at;
}

void World::respawn(int player) {
    Actor &p = _actors[size_t(player)];
    // The body stays where it fell, in its player's colour (its tag), a corpse like any other.
    const int body = spawn(_defPlayer, p.pos, p.z, p.angle);
    Actor &b = _actors[size_t(body)];
    b.state = p.state;
    b.tics = p.tics;
    b.flags = p.flags | actorflag::kCorpse;
    b.health = 0;
    b.tag = player;
    b.vel = p.vel;
    b.velZ = p.velZ;

    PlayerState fresh;
    const PlayerState &old = _players[size_t(player)];
    fresh.frags = old.frags;
    fresh.kills = old.kills;
    fresh.items = old.items;
    fresh.secrets = old.secrets;
    _players[size_t(player)] = fresh;
    placeAtStart(player);
    carry(Inventory(), player);
    _players[size_t(player)].useHeld = true;
    telefrag(player, _actors[size_t(player)].pos);
    spawn(_defFog, _actors[size_t(player)].pos + direction(_actors[size_t(player)].angle) * 20,
          _actors[size_t(player)].z, 0);
    soundAt(Sound::kTeleport, _actors[size_t(player)].pos);
    jumpView(player);
    enterSector(player, _actors[size_t(player)].sector);
}

void World::telefrag(int actor, Vec2 at) {
    const float radius = _catalog[_actors[size_t(actor)].def].radius;
    for (size_t i = 0; i < _actors.size(); ++i) {
        const Actor &o = _actors[i];
        const ThingDef &od = _catalog[o.def];
        if (int(i) != actor && (od.flags & defflag::kSolid) && (od.flags & defflag::kShootable) &&
            !(o.flags & (actorflag::kRemoved | actorflag::kCorpse)) && length(o.pos - at) < radius + od.radius)
            damage(int(i), kNone, actor, 10000);
    }
}

void World::jumpView(int player) {
    Actor &a = _actors[size_t(player)];
    a.prevPos = a.pos;
    a.prevZ = a.z;
    PlayerState &ps = _players[size_t(player)];
    ps.prevAngle = a.angle;
    ps.prevPitch = ps.pitch;
    ps.prevViewZ = viewZ(player);
    ps.viewJumped = true;
}

bool World::inRun(int state, int run) const {
    // A run's states are one after another: it ends at the first whose next isn't the one after it.
    const std::vector<State> &states = _catalog.states();
    for (int s = run; s >= 0 && s < int(states.size()); ++s) {
        if (s == state)
            return true;
        if (states[size_t(s)].next != s + 1)
            return false;
    }
    return false;
}

int World::frags(int player) const {
    const PlayerState &ps = _players[size_t(player)];
    int total = 0;
    for (int i = 0; i < kMaxPlayers; ++i)
        total += i == player ? -ps.frags[size_t(i)] : ps.frags[size_t(i)];
    return total;
}

void World::remove(int actor) {
    if (isPlayer(actor))
        return;
    _actors[size_t(actor)].flags = actorflag::kRemoved;
    for (Actor &a : _actors) {
        if (a.target == actor)
            a.target = kNone;
        if (a.owner == actor)
            a.owner = kNone;
    }
    for (PlayerState &ps : _players)
        if (ps.attacker == actor)
            ps.attacker = kNone;
}

bool World::setState(int actor, int state) {
    for (int guard = 0; guard < 16; ++guard) {
        if (state < 0) {
            remove(actor);
            return false;
        }
        Actor &a = _actors[size_t(actor)];
        const State &s = _catalog.states()[size_t(state)];
        a.state = state;
        a.tics = s.tics;
        // A chase that finds no one begins the spawn run, whose look may wake into the see run's chase again, so a
        // step may begin once inside itself; a chase in a spawn run, a look in a see run, or two monsters' pain
        // runs hitting back would otherwise begin again without end.
        const std::pair<int, int> step{actor, state};
        if (std::count(_beginning.begin(), _beginning.end(), step) < 2) {
            _beginning.push_back(step);
            runAct(actor, s.act);
            _beginning.pop_back();
        }
        if (a.flags & actorflag::kRemoved)
            return false;
        if (a.state != state || s.tics != 0)
            return true;
        state = s.next;
    }
    return true;
}

void World::runAct(int actor, Act act) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    switch (act) {
    case Act::kNone:
        break;
    case Act::kLook: {
        bool woke = false;
        const int heard = a.sector == kNone ? 0 : _noise[size_t(a.sector)];
        if (!(a.flags & actorflag::kAmbush) && !deafMonsters && heard != 0 &&
            _time + 1 - uint32_t(heard) <= rules::kNoiseTics && isPlayer(_noiseBy[size_t(a.sector)]) &&
            _actors[size_t(_noiseBy[size_t(a.sector)])].health > 0) {
            a.target = _noiseBy[size_t(a.sector)];
            a.hearing = true;
            a.heard = _noiseFrom[size_t(a.sector)];
            woke = true;
        } else {
            woke = lookForPlayer(actor, false);
        }
        if (woke) {
            cry(d.sightSound, actor);
            setState(actor, d.see);
        }
        break;
    }
    case Act::kChase:
        chase(actor);
        break;
    case Act::kFace:
        faceTarget(actor);
        break;
    case Act::kMelee:
        if (a.target != kNone && checkMeleeRange(actor)) {
            sound(d.attackSound, actor);
            int hurt = random::between(_rng, d.meleeMin, d.meleeMax);
            damage(a.target, actor, actor, hurt);
        }
        a.flags |= actorflag::kJustAttacked;
        break;
    case Act::kShoot: {
        if (a.target == kNone)
            break;
        faceTarget(actor);
        sound(d.attackSound, actor);
        const Actor &t = _actors[size_t(a.target)];
        const float eye = a.z + _catalog[a.def].height * 0.6f;
        const float distance = std::max(1.0f, length(t.pos - a.pos));
        const float slope = (t.z + heightOf(t) * 0.5f - eye) / distance;
        // A cloaked target is harder to hit.
        const float spread = shadowy(a.target) ? d.spread * 2 : d.spread;
        for (int p = 0; p < d.pellets; ++p) {
            const float off = random::between(_rng, -spread, spread);
            const int hurt = random::between(_rng, d.damageMin, d.damageMax);
            hitscan(actor, a.angle + off, slope, rules::kHitscanRange, hurt);
        }
        a.flags |= actorflag::kJustAttacked;
        break;
    }
    case Act::kMissile:
        if (a.target != kNone) {
            faceTarget(actor);
            const Actor &t = _actors[size_t(a.target)];
            const float eye = a.z + _catalog[a.def].height * 0.5f;
            const float distance = std::max(1.0f, length(t.pos - a.pos));
            const float slope = (t.z + heightOf(t) * 0.5f - eye) / distance;
            fireProjectile(actor, d.projectile, a.angle, slope);
        }
        a.flags |= actorflag::kJustAttacked;
        break;
    case Act::kScream:
        cry(d.deathSound, actor);
        break;
    case Act::kFall:
        a.flags |= actorflag::kCorpse;
        break;
    case Act::kExplode: {
        const int source = d.kind == ThingKind::kProjectile ? a.owner : a.target;
        splash(actor, source, d.splash, d.splash);
        scorch(a.pos, a.z + d.height * 0.5f, std::min(float(d.splash) / 4, rules::kScorchMost));
        break;
    }
    case Act::kPain:
        cry(d.painSound, actor);
        break;
    case Act::kGuard:
        guard(actor);
        break;
    case Act::kDrip:
        drip(actor);
        break;
    }
}

void World::tick(const TickInput &input) {
    tick(std::vector<TickInput>{input});
}

void World::tick(const std::vector<TickInput> &inputs) {
    ++_time;
    keepPrevious();
    std::vector<Vec2> from(_players.size());
    for (int i = 0; i < players(); ++i) {
        _players[size_t(i)].viewJumped = false;
        from[size_t(i)] = _actors[size_t(i)].prevPos;
    }
    static const TickInput kNothing;
    for (int i = 0; i < players(); ++i)
        tickPlayer(i, size_t(i) < inputs.size() ? inputs[size_t(i)] : kNothing);
    for (size_t i = _players.size(); i < _actors.size(); ++i)
        if (!(_actors[i].flags & actorflag::kRemoved))
            tickActor(int(i));
    tickMovers();
    tickPushes();
    tickSectors();
    carryOnFloors();
    fireDeaths();
    tickScripts();
    // A deathmatch's items come back where they were, and Merciless's monsters, each as it's due.
    for (size_t i = 0; i < _comebacks.size();) {
        Comeback &due = _comebacks[i];
        if (due.at > _time) {
            ++i;
            continue;
        }
        // A monster waits while something stands where it'd come back, trying again a second on.
        if (due.corpse != kNone && placeTaken(due.def, due.pos)) {
            due.at = _time + kTicRate;
            ++i;
            continue;
        }
        const Comeback c = due;
        _comebacks.erase(_comebacks.begin() + std::ptrdiff_t(i));
        if (c.corpse != kNone) {
            const Actor &body = _actors[size_t(c.corpse)];
            if (!(body.flags & actorflag::kRemoved) && (body.flags & actorflag::kCorpse) && body.def == c.def)
                remove(c.corpse);
        }
        const int k = spawn(c.def, c.pos, rules::kOnFloor, c.angle);
        _actors[size_t(k)].tag = c.tag;
        spawn(_defFog, c.pos, _actors[size_t(k)].z, 0);
        soundAt(Sound::kTeleport, c.pos);
    }
    if (_rules.mode == PlayMode::kDeathmatch && _rules.timeLimit > 0 && _exit == Exit::kNone &&
        _time >= uint32_t(_rules.timeLimit) * 60 * kTicRate)
        _exit = Exit::kNormal;
    // Dying alone starts the map again, so an exit the player set off this tick before dying counts for nothing.
    if (_rules.mode == PlayMode::kSingle && _actors[0].health <= 0)
        _exit = Exit::kNone;
    // Only a teleport moves a player's previous place in a tick: the view jumps, so all of it is drawn
    // as the tick left it.
    for (int i = 0; i < players(); ++i)
        if (_actors[size_t(i)].prevPos != from[size_t(i)]) {
            keepPrevious();
            break;
        }
}

void World::keepPrevious() {
    for (Actor &a : _actors) {
        a.prevPos = a.pos;
        a.prevZ = a.z;
    }
    for (int i = 0; i < players(); ++i) {
        PlayerState &ps = _players[size_t(i)];
        ps.prevAngle = _actors[size_t(i)].angle;
        ps.prevPitch = ps.pitch;
        ps.prevViewZ = viewZ(i);
        ps.viewJumped = true;
    }
    // Kept here rather than by the movers: whatever moves a plane in a tick is drawn moving over it.
    _prevFloorZ.resize(_level.sectors.size());
    _prevCeilZ.resize(_level.sectors.size());
    for (size_t s = 0; s < _level.sectors.size(); ++s) {
        _prevFloorZ[s] = _level.sectors[s].floorZ;
        _prevCeilZ[s] = _level.sectors[s].ceilZ;
    }
}

void World::tickActor(int actor) {
    Actor &a = _actors[size_t(actor)];
    const ThingDef &d = _catalog[a.def];
    if (d.kind == ThingKind::kProjectile && !(a.flags & actorflag::kCorpse)) {
        tickProjectile(actor);
        if (a.flags & actorflag::kRemoved)
            return;
    } else {
        if (a.vel.x != 0 || a.vel.y != 0)
            moveActor(actor);
        if (d.kind != ThingKind::kEffect)
            zMovement(actor);
    }
    // A sleeping monster's reaction time waits for it to wake.
    if (a.reaction > 0 && a.target != kNone)
        --a.reaction;
    if (a.threshold > 0)
        --a.threshold;
    if (d.kind == ThingKind::kMonster && !(a.flags & actorflag::kCorpse) &&
        _catalog.states()[size_t(a.state)].act == Act::kChase)
        tryWalk(actor);
    if (a.tics > 0 && --a.tics == 0)
        setState(actor, _catalog.states()[size_t(a.state)].next);
}

float World::viewZ(int player) const {
    const Actor &p = _actors[size_t(player)];
    const PlayerState &ps = _players[size_t(player)];
    const float bob = maths::sin(ps.bobPhase) * ps.bob * 0.5f * viewBob;
    return std::min(p.z + ps.viewHeight + bob, p.ceilZ - 4);
}

void World::tickPlayer(int player, const TickInput &input) {
    Actor &p = _actors[size_t(player)];
    PlayerState &ps = _players[size_t(player)];
    if (ps.messageTics > 0 && --ps.messageTics == 0)
        ps.message.clear();
    if (ps.damageFlash > 0)
        --ps.damageFlash;
    if (ps.bonusFlash > 0)
        --ps.bonusFlash;
    if (ps.suitTics > 0)
        --ps.suitTics;
    if (ps.shieldTics > 0)
        --ps.shieldTics;
    if (ps.gogglesTics > 0)
        --ps.gogglesTics;
    if (ps.cloakTics > 0)
        --ps.cloakTics;
    int every = 0;
    const int cell = cellSize(player, &every);
    if (ps.charge < cell && every > 0 && ++ps.chargeTics >= every) {
        ++ps.charge;
        ps.chargeTics = 0;
    }
    ps.charge = std::min(ps.charge, cell);

    if (p.health <= 0) {
        p.flags &= ~actorflag::kCrouched;
        ++ps.deadTics;
        ps.viewHeight = std::max(rules::kDeadViewHeight, ps.viewHeight - 1);
        ps.bob = 0;
        if (ps.attacker != kNone) {
            const Vec2 to = _actors[size_t(ps.attacker)].pos - p.pos;
            p.angle += std::clamp(wrapAngle(angleOf(to) - p.angle), -0.05f, 0.05f);
        }
        const bool press = input.use || input.fire;
        const bool again = ps.deadTics > kTicRate && press && !ps.useHeld;
        ps.useHeld = press;
        moveActor(player);
        zMovement(player);
        animatePlayer(player, false);
        if (again && _rules.mode == PlayMode::kSingle)
            _restart = true;
        else if (again)
            respawn(player);
        return;
    }

    if (ps.terminal) {
        // A terminal's screen is up: Use (or moving away) puts it down.
        if (input.use && !ps.useHeld) {
            ps.terminal = 0;
            ps.speaker = kNone;
        }
        ps.useHeld = input.use;
    }

    p.angle = wrapAngle(p.angle + input.turn);
    ps.pitch = input.centre ? 0 : std::clamp(ps.pitch + input.look, -rules::kMaxPitch, rules::kMaxPitch);

    const Vec2 forward = direction(p.angle);
    const Vec2 right = direction(p.angle - kPi / 2);
    Vec2 wish = forward * std::clamp(input.forward, -1.0f, 1.0f) + right * std::clamp(input.strafe, -1.0f, 1.0f);
    if (length(wish) > 1)
        wish = normalized(wish);
    if (length(wish) > 0.1f && ps.terminal) {
        ps.terminal = 0;
        ps.speaker = kNone;
    }
    const bool clipless = noclip && player == 0;
    // In water to the waist, the player swims: up and down as they look, or with Jump and Crouch.
    const Sector *in = p.sector != kNone ? &_level.sectors[size_t(p.sector)] : nullptr;
    const bool wet = in && in->water() && !clipless;
    const bool wasSwimming = ps.swimming;
    ps.swimming = wet && in->waterZ > p.z + _catalog[p.def].height * 0.5f;
    // Down at once; up again only where there's room to stand, so a crouch under a low opening holds there.
    if (input.crouch && !clipless && !ps.swimming) {
        p.flags |= actorflag::kCrouched;
    } else if (p.flags & actorflag::kCrouched) {
        float floorZ = 0;
        float ceilZ = 0;
        heightsAt(p, p.pos, floorZ, ceilZ);
        if (ceilZ - p.z >= _catalog[p.def].height)
            p.flags &= ~actorflag::kCrouched;
    }
    const bool crouched = p.flags & actorflag::kCrouched;
    const float speed = (input.run ? rules::kRunSpeed : rules::kWalkSpeed) * (crouched ? rules::kCrouchSpeed : 1) *
                        (ps.swimming ? rules::kSwimSpeed : 1);
    const bool onFloor = p.flags & actorflag::kOnFloor;
    // On a ladder, pushing forward climbs, up or, looking down, down; back climbs down, and a jump lets go,
    // pushed off. Looking down rather than at the feet: the view only looks so far (rules::kMaxPitch). At its
    // foot, not climbing, the player only stands there.
    float top = 0;
    Vec2 away;
    const bool jumped = input.jump && !ps.jumpHeld;
    const bool atLadder = !clipless && ladderAt(p, forward, top, away) != kNone;
    const float push = std::clamp(input.forward, -1.0f, 1.0f);
    const float way = std::fabs(push) < 0.1f ? 0 : push > 0 && ps.pitch > -0.15f ? 1 : -1;
    ps.climbing = atLadder && !jumped && (p.z > p.floorZ + 0.01f || way > 0);
    if (ps.climbing) {
        p.velZ = way * rules::kClimbSpeed * std::max(std::fabs(push), 0.5f);
        // Not past its top: the feet stop there, where the floor beyond is a step forward.
        p.velZ = std::min(p.velZ, top - p.z);
    } else if (jumped && atLadder && p.z > p.floorZ + 0.01f) {
        p.vel += away * rules::kWalkSpeed;
        p.velZ = rules::kJumpSpeed * 0.5f;
    } else if (jumped && wet && p.z < in->waterZ && p.z + rules::kViewHeight > in->waterZ - 4) {
        // Treading water with the eyes out, a jump climbs out onto a ledge as one from a floor does.
        p.velZ = rules::kJumpSpeed;
    } else if (ps.swimming) {
        // Along the view, as far up or down as it looks (rules::kMaxPitch), and straight up or down with Jump
        // and Crouch.
        const float slope = ps.pitch * rules::kPitchSlope;
        const float along = std::clamp(input.forward, -1.0f, 1.0f) * slope / std::sqrt(1 + slope * slope);
        const float up = std::clamp(along + (input.jump ? 1.0f : 0.0f) - (input.crouch ? 1.0f : 0.0f), -1.0f, 1.0f);
        p.velZ += up * speed * (1 - rules::kFriction) * rules::kSwimRise;
        p.velZ *= rules::kWaterDrag;
    } else if (jumped && onFloor && !clipless && !crouched) {
        p.velZ = rules::kJumpSpeed;
        p.flags &= ~actorflag::kOnFloor;
    }
    // In the water at all, treading it at the surface too, the player swims about as freely as they walk.
    const bool treading = wet && p.z < in->waterZ;
    const float control = onFloor || clipless || ps.climbing || treading ? 1.0f : rules::kAirControl;
    p.vel += wish * (speed * (1 - rules::kFriction) * control);
    if (ps.swimming && !wasSwimming && p.velZ < -2)
        sound(Sound::kSplash, player);

    ps.jumpHeld = input.jump;

    moveActor(player);
    if (clipless) {
        p.z = std::clamp(p.z, p.floorZ, std::max(p.floorZ, p.ceilZ - rules::kPlayerHeight));
        p.velZ = 0;
    } else {
        zMovement(player);
    }

    // The eye eases back after a landing or a step up, and down and up as the player crouches and stands.
    const float eye = crouched ? rules::kCrouchViewHeight : rules::kViewHeight;
    ps.viewHeight += (eye - ps.viewHeight) * 0.18f;
    if (std::fabs(ps.viewHeight - eye) < 0.05f)
        ps.viewHeight = eye;
    const float moving = length(p.vel);
    ps.bob = (p.flags & actorflag::kOnFloor) ? std::min(moving * moving * 0.08f, rules::kMaxBob) : ps.bob * 0.9f;
    ps.bobPhase = std::fmod(ps.bobPhase + 2 * kPi / 34, 2 * kPi);

    if (input.use && !ps.useHeld && !ps.terminal)
        useLines(player);
    ps.useHeld = input.use;
    if (input.itemCycle != 0 && !ps.pack.empty()) {
        const int n = int(ps.pack.size());
        ps.chosen = ((ps.chosen + (input.itemCycle > 0 ? 1 : -1)) % n + n) % n;
    }
    if (input.useItem)
        useItem(player);

    const bool fired = tickWeapon(player, input);
    touchPickups(player);
    if (p.health > 0)
        animatePlayer(player, fired);

    const Sector *here = p.sector != kNone ? &_level.sectors[size_t(p.sector)] : nullptr;
    // Breath: held with the eye under water, out of it at once; the hazard suit breathes for its wearer.
    const bool under = here && here->water() && here->waterZ > p.z + ps.viewHeight && !clipless;
    if (!under || ps.suitTics > 0) {
        ps.air = std::min(ps.air + rules::kAirBack, rules::kAirTics);
    } else if (ps.air > 0) {
        --ps.air;
    } else if (_time % kTicRate == 0) {
        damage(player, kNone, kNone, rules::kDrownDamage);
    }
    if (here && here->damage > 0 && p.z <= p.floorZ + 0.5f && ps.suitTics == 0) {
        ps.floorDamage += float(here->damage) / kTicRate;
        if (ps.floorDamage >= 1) {
            const int hurt = int(ps.floorDamage);
            ps.floorDamage -= float(hurt);
            damage(player, kNone, kNone, hurt);
        }
    }
}

void World::animatePlayer(int player, bool fired) {
    Actor &a = _actors[size_t(player)];
    const ThingDef &d = _catalog[a.def];
    const auto advance = [&] {
        if (a.tics > 0 && --a.tics == 0)
            setState(player, _catalog.states()[size_t(a.state)].next);
    };
    if (a.health <= 0) {
        if (d.death >= 0 && !inRun(a.state, d.death))
            setState(player, d.death);
        else
            advance();
        return;
    }
    if (fired && d.missile >= 0) {
        setState(player, d.missile);
        return;
    }
    if ((d.missile >= 0 && inRun(a.state, d.missile)) || (d.pain >= 0 && inRun(a.state, d.pain))) {
        advance();
        return;
    }
    const bool walking = length(a.vel) > 0.5f && (a.flags & actorflag::kOnFloor);
    if (walking && d.see >= 0 && !inRun(a.state, d.see))
        setState(player, d.see);
    else if (walking && d.see >= 0)
        advance();
    else if (!walking && d.spawn >= 0 && !inRun(a.state, d.spawn))
        setState(player, d.spawn);
}

bool World::hasAmmoFor(int player, int weapon) const {
    const WeaponDef &w = _catalog.weapon(weapon);
    const PlayerState &ps = _players[size_t(player)];
    return w.ammo < 0 || ps.ammo[size_t(w.ammo)] >= w.perShot || (w.charge > 0 && ps.charge > 0);
}

int World::cellSize(int player, int *rechargeTics) const {
    const PlayerState &ps = _players[size_t(player)];
    int most = 0;
    int quickest = 0;
    for (int i = 0; i < kWeapons; ++i) {
        const WeaponDef &w = _catalog.weapon(i);
        if (!ps.weapons[size_t(i)] || w.charge <= 0)
            continue;
        most = std::max(most, w.charge);
        const int every = std::max(1, w.rechargeTics);
        quickest = quickest == 0 ? every : std::min(quickest, every);
    }
    if (rechargeTics)
        *rechargeTics = quickest;
    return most;
}

void World::bestWeapon(int player) {
    PlayerState &ps = _players[size_t(player)];
    // The launcher is left out: it's not a weapon to be handed by surprise.
    for (int w : {kPlasmaGun, kRifle, kScattergun, kPistol, kFist})
        if (ps.weapons[size_t(w)] && hasAmmoFor(player, w)) {
            if (w != ps.weapon) {
                ps.pendingWeapon = w;
                ps.switchTics = rules::kSwitchTics;
            }
            return;
        }
}

bool World::tickWeapon(int player, const TickInput &input) {
    PlayerState &ps = _players[size_t(player)];
    if (ps.cooldown > 0)
        --ps.cooldown;
    if (ps.flashTics > 0)
        --ps.flashTics;

    int choose = -1;
    if (input.weapon >= 0 && input.weapon < kWeapons && ps.weapons[size_t(input.weapon)])
        choose = input.weapon;
    if (input.cycle != 0) {
        const int from = ps.pendingWeapon >= 0 ? ps.pendingWeapon : ps.weapon;
        for (int step = 1; step < kWeapons; ++step) {
            const int w = (from + input.cycle * step + kWeapons * 2) % kWeapons;
            if (ps.weapons[size_t(w)]) {
                choose = w;
                break;
            }
        }
    }
    if (choose >= 0 && choose != ps.weapon && choose != ps.pendingWeapon) {
        ps.pendingWeapon = choose;
        if (ps.switchTics == 0)
            ps.switchTics = rules::kSwitchTics;
    }
    if (ps.switchTics > 0) {
        --ps.switchTics;
        // Half the time lowering the old weapon, half raising the new.
        if (ps.switchTics == rules::kSwitchTics / 2 && ps.pendingWeapon >= 0) {
            ps.weapon = ps.pendingWeapon;
            ps.pendingWeapon = -1;
            sound(Sound::kWeaponUp, player);
        }
        return false;
    }
    if (!input.fire) {
        ps.refire = 0;
        return false;
    }
    if (ps.cooldown > 0)
        return false;
    if (!hasAmmoFor(player, ps.weapon)) {
        // A gun with a cell is kept up, its next shot on the way.
        if (_catalog.weapon(ps.weapon).charge <= 0)
            bestWeapon(player);
        return false;
    }
    fireWeapon(player);
    ++ps.refire;
    return true;
}

void World::fireWeapon(int player) {
    PlayerState &ps = _players[size_t(player)];
    Actor &p = _actors[size_t(player)];
    const WeaponDef &w = _catalog.weapon(ps.weapon);
    // Its ammo first, its cell once that's out.
    if (w.ammo >= 0 && ps.ammo[size_t(w.ammo)] >= w.perShot)
        ps.ammo[size_t(w.ammo)] -= w.perShot;
    else if (w.ammo >= 0)
        --ps.charge;
    ps.cooldown = w.cooldown;
    ps.flashTics = w.flash;
    noiseAlert(player, ps.weapon == kFist ? rules::kFistReach : rules::kShotReach);

    int victim = kNone;
    float slope = aimSlope(player, p.angle, rules::kHitscanRange, victim);
    if (victim == kNone)
        slope = ps.pitch * rules::kPitchSlope;
    if (w.melee) {
        int hurt = random::between(_rng, w.damageMin, w.damageMax);
        if (ps.berserk)
            hurt *= w.berserk;
        int near = kNone;
        const float meleeSlope = aimSlope(player, p.angle, rules::kMeleeRange, near);
        const Trace t = trace(player, p.pos, p.z + rules::kPlayerHeight * 0.6f, p.angle,
                              near != kNone ? meleeSlope : slope, rules::kMeleeRange);
        if (t.actor != kNone) {
            sound(w.sound, player);
            p.angle = angleOf(_actors[size_t(t.actor)].pos - p.pos);
        }
        hitscan(player, p.angle, near != kNone ? meleeSlope : slope, rules::kMeleeRange, hurt);
        return;
    }
    sound(w.sound, player);
    // Held down, the trigger fires wilder shot by shot.
    const float spread = w.spread + w.refireSpread * float(std::min(ps.refire, w.refireShots));
    const bool aimed = (w.spread > 0 || w.refireSpread > 0) && !(w.steadyFirst && ps.refire == 0);
    for (int i = 0; i < w.pellets; ++i) {
        float angle = p.angle;
        if (aimed)
            angle += random::between(_rng, -spread, spread);
        if (!w.projectile.empty()) {
            fireProjectile(player, w.projectile, angle, slope);
            continue;
        }
        const int hurt = random::between(_rng, w.damageMin, w.damageMax);
        hitscan(player, angle, slope, rules::kHitscanRange, hurt);
    }
}

bool World::pickupStays(const Actor &item) const {
    const ThingDef &d = _catalog[item.def];
    return _rules.mode != PlayMode::kSingle && !(item.flags & actorflag::kDropped) &&
           (d.pickup == Pickup::kWeapon || d.pickup == Pickup::kKey);
}

void World::touchPickups(int player) {
    const Actor &p = _actors[size_t(player)];
    PlayerState &ps = _players[size_t(player)];
    for (size_t i = _players.size(); i < _actors.size(); ++i) {
        const Actor &a = _actors[i];
        if (a.flags & actorflag::kRemoved)
            continue;
        const ThingDef &d = _catalog[a.def];
        if (d.kind != ThingKind::kPickup)
            continue;
        if (length(a.pos - p.pos) > d.radius + rules::kPlayerRadius)
            continue;
        if (a.z > p.z + rules::kPlayerHeight || a.z + d.height < p.z - 8)
            continue;
        if (!(d.carried ? stash(player, a.def) : givePickup(player, a)))
            continue;
        if (d.flags & defflag::kCountItem)
            ++ps.items;
        tell(player, d.message);
        ps.bonusFlash = std::min(ps.bonusFlash + 10, 30);
        const bool power = d.pickup == Pickup::kSuit || d.pickup == Pickup::kMap || d.pickup == Pickup::kShield ||
                           d.pickup == Pickup::kBerserk || d.pickup == Pickup::kGoggles || d.pickup == Pickup::kCloak ||
                           d.pickup == Pickup::kLife;
        sound(d.pickup == Pickup::kWeapon ? Sound::kWeaponUp
              : power && !d.carried       ? Sound::kPowerup
                                          : Sound::kItem,
              player);
        if (pickupStays(a))
            continue;
        if (_rules.mode == PlayMode::kDeathmatch && !(a.flags & actorflag::kDropped))
            _comebacks.push_back({a.def, a.pos, a.angle, a.tag, _time + rules::kComebackTics});
        remove(int(i));
    }
}

bool World::stash(int player, int def) {
    std::vector<Carried> &pack = _players[size_t(player)].pack;
    for (Carried &c : pack)
        if (c.def == def) {
            if (c.count >= rules::kPackMost)
                return false;
            ++c.count;
            return true;
        }
    if (int(pack.size()) >= rules::kPackKinds)
        return false;
    pack.push_back({def, 1});
    return true;
}

void World::useItem(int player) {
    PlayerState &ps = _players[size_t(player)];
    if (ps.pack.empty())
        return;
    ps.chosen = std::clamp(ps.chosen, 0, int(ps.pack.size()) - 1);
    Carried &c = ps.pack[size_t(ps.chosen)];
    const ThingDef &d = _catalog[c.def];
    Actor item;
    item.def = c.def;
    // "Field kit (carried: ...)" said as "the field kit".
    std::string name = d.label.substr(0, d.label.find(" ("));
    if (!name.empty() && name[0] >= 'A' && name[0] <= 'Z')
        name[0] = char(name[0] - 'A' + 'a');
    if (!givePickup(player, item)) {
        tell(player, "You don't need the " + name + " now.");
        sound(Sound::kNoWay, player);
        return;
    }
    tell(player, "Used the " + name + ".");
    sound(Sound::kPowerup, player);
    ps.bonusFlash = std::min(ps.bonusFlash + 10, 30);
    if (--c.count == 0) {
        ps.pack.erase(ps.pack.begin() + ps.chosen);
        ps.chosen = std::min(ps.chosen, std::max(0, int(ps.pack.size()) - 1));
    }
}

bool World::givePickup(int player, const Actor &item) {
    const ThingDef &d = _catalog[item.def];
    Actor &p = _actors[size_t(player)];
    PlayerState &ps = _players[size_t(player)];
    const bool generous = doublesAmmo(_skill);
    auto giveAmmo = [&](int type, int amount) {
        if (ps.ammo[size_t(type)] >= ps.maxAmmo[size_t(type)])
            return false;
        if (item.flags & actorflag::kDropped)
            amount = std::max(1, amount / 2);
        if (generous)
            amount *= 2;
        const bool had = ps.ammo[size_t(type)] > 0;
        ps.ammo[size_t(type)] = std::min(ps.maxAmmo[size_t(type)], ps.ammo[size_t(type)] + amount);
        // Out of ammo with the fist or pistol up: the weapon this ammo is for, if they have it.
        if (!had && (ps.weapon == kFist || ps.weapon == kPistol))
            for (int w = kWeapons - 1; w > kPistol; --w)
                if (ps.weapons[size_t(w)] && _catalog.weapon(w).ammo == type && w != kLauncher) {
                    ps.pendingWeapon = w;
                    ps.switchTics = rules::kSwitchTics;
                    break;
                }
        return true;
    };
    switch (d.pickup) {
    case Pickup::kNone:
        return false;
    case Pickup::kHealth:
        if (p.health >= rules::kHealthMax)
            return false;
        p.health = std::min(rules::kHealthMax, p.health + d.amount);
        return true;
    case Pickup::kHealthBonus:
        p.health = std::min(200, p.health + d.amount);
        return true;
    case Pickup::kArmor:
        if (ps.armor >= d.amount)
            return false;
        ps.armor = d.amount;
        ps.armorClass = d.sub;
        return true;
    case Pickup::kArmorBonus:
        ps.armor = std::min(200, ps.armor + d.amount);
        if (ps.armorClass == 0)
            ps.armorClass = 1;
        return true;
    case Pickup::kAmmo:
        return giveAmmo(d.sub, d.amount);
    case Pickup::kWeapon: {
        const bool had = ps.weapons[size_t(d.sub)];
        // One that stays for the others is taken only by a player without it.
        if (had && pickupStays(item))
            return false;
        const int ammo = _catalog.weapon(d.sub).ammo;
        const bool gotAmmo = ammo >= 0 && giveAmmo(ammo, d.amount);
        if (had)
            return gotAmmo;
        ps.weapons[size_t(d.sub)] = true;
        ps.pendingWeapon = d.sub;
        ps.switchTics = rules::kSwitchTics;
        return true;
    }
    case Pickup::kBackpack:
        if (!ps.backpack) {
            for (int t = 0; t < kAmmoTypes; ++t)
                ps.maxAmmo[size_t(t)] *= 2;
            ps.backpack = true;
        }
        for (int t = 0; t < kAmmoTypes; ++t)
            ps.ammo[size_t(t)] = std::min(ps.maxAmmo[size_t(t)], ps.ammo[size_t(t)] + rules::kBackpackAmmo[t]);
        return true;
    case Pickup::kKey:
        if (ps.keys[size_t(d.sub - 1)])
            return false;
        ps.keys[size_t(d.sub - 1)] = true;
        return true;
    case Pickup::kSuit:
        ps.suitTics = d.amount;
        return true;
    case Pickup::kMap:
        ps.scanner = true;
        return true;
    case Pickup::kShield:
        ps.shieldTics = d.amount;
        return true;
    case Pickup::kGoggles:
        ps.gogglesTics = d.amount;
        return true;
    case Pickup::kCloak:
        ps.cloakTics = d.amount;
        return true;
    case Pickup::kTreasure:
        award(player, d.amount);
        return true;
    case Pickup::kLife:
        ps.lives = std::min(ps.lives + 1, rules::kMostLives);
        p.health = std::max(p.health, d.amount);
        return true;
    case Pickup::kBerserk:
        ps.berserk = true;
        p.health = std::max(p.health, d.amount);
        if (ps.weapon != kFist) {
            ps.pendingWeapon = kFist;
            ps.switchTics = rules::kSwitchTics;
        }
        return true;
    }
    return false;
}

void World::message(const std::string &text) {
    for (int i = 0; i < players(); ++i)
        tell(i, text);
}

void World::tell(int player, std::string text) {
    if (text.empty())
        return;
    PlayerState &ps = _players[size_t(player)];
    ps.message = std::move(text);
    ps.messageTics = rules::kMessageTics;
}

void World::sound(Sound s, int actor) {
    if (s == Sound::kNone)
        return;
    _sounds.push_back({s, _actors[size_t(actor)].pos, actor, isPlayer(actor)});
}

void World::cry(Sound s, int actor) {
    if (s != Sound::kNone)
        _sounds.push_back({s, _actors[size_t(actor)].pos, actor, isPlayer(actor), true});
}

void World::soundAt(Sound s, Vec2 pos) {
    if (s != Sound::kNone)
        _sounds.push_back({s, pos, kNone, false});
}

std::vector<SoundEvent> World::takeSounds() {
    std::vector<SoundEvent> out;
    out.swap(_sounds);
    return out;
}

Inventory World::inventory(int player) const {
    const PlayerState &ps = _players[size_t(player)];
    Inventory inv;
    inv.score = ps.score;
    inv.lives = ps.lives;
    // One dead as the map ends starts the next afresh, but for the score and lives.
    if (_actors[size_t(player)].health <= 0)
        return inv;
    inv.health = _actors[size_t(player)].health;
    inv.armor = ps.armor;
    inv.armorClass = ps.armorClass;
    inv.ammo = ps.ammo;
    inv.maxAmmo = ps.maxAmmo;
    inv.weapons = ps.weapons;
    inv.backpack = ps.backpack;
    inv.weapon = ps.pendingWeapon >= 0 ? ps.pendingWeapon : ps.weapon;
    for (const Carried &c : ps.pack)
        inv.pack.push_back({_catalog[c.def].name, c.count});
    return inv;
}

void World::carry(const Inventory &inventory, int player) {
    PlayerState &ps = _players[size_t(player)];
    _actors[size_t(player)].health = inventory.health;
    ps.armor = inventory.armor;
    ps.armorClass = inventory.armorClass;
    ps.ammo = inventory.ammo;
    ps.maxAmmo = inventory.maxAmmo;
    ps.weapons = inventory.weapons;
    ps.backpack = inventory.backpack;
    ps.weapon = inventory.weapons[size_t(inventory.weapon)] ? inventory.weapon : kFist;
    ps.pendingWeapon = -1;
    ps.charge = cellSize(player);
    ps.chargeTics = 0;
    ps.score = std::clamp(inventory.score, 0, rules::kMostScore);
    ps.lives = std::clamp(inventory.lives, 1, rules::kMostLives);
    // What this project no longer has, or no longer carries, is left behind.
    ps.pack.clear();
    ps.chosen = 0;
    for (const PackItem &item : inventory.pack) {
        const int def = _catalog.find(item.type);
        if (def >= 0 && _catalog[def].carried && item.count > 0 && int(ps.pack.size()) < rules::kPackKinds)
            ps.pack.push_back({def, std::min(item.count, rules::kPackMost)});
    }
}

void World::award(int player, int points) {
    PlayerState &ps = _players[size_t(player)];
    const int before = ps.score;
    ps.score = int(std::clamp(int64_t(ps.score) + points, int64_t(0), int64_t(rules::kMostScore)));
    const int more = ps.score / rules::kLifeEvery - before / rules::kLifeEvery;
    if (more > 0 && ps.lives < rules::kMostLives) {
        ps.lives = std::min(ps.lives + more, rules::kMostLives);
        tell(player, "An extra life!");
        sound(Sound::kPowerup, player);
    }
}

bool World::arrive(int tag) {
    const auto dest = std::find_if(_level.things.begin(), _level.things.end(),
                                   [&](const Thing &t) { return t.type == "teleport_dest" && t.tag == tag; });
    if (dest == _level.things.end() || _level.sectorAt(dest->pos) == kNone)
        return false;
    placePlayer(dest->pos, radians(dest->angle));
    for (int i = 1; i < players(); ++i)
        placePlayer(roomNear(i, dest->pos), radians(dest->angle), i);
    return true;
}

void World::holdUse() {
    for (PlayerState &ps : _players)
        ps.useHeld = true;
}

void World::placePlayer(Vec2 pos, float angle, int player) {
    Actor &p = _actors[size_t(player)];
    const int sector = _level.sectorAt(pos, p.sector);
    if (sector == kNone)
        return;
    p.pos = pos;
    p.angle = angle;
    p.vel = {};
    p.sector = sector;
    heightsAt(p, pos, p.floorZ, p.ceilZ);
    p.z = p.floorZ;
    p.flags |= actorflag::kOnFloor;
    keepPrevious();
}

void World::giveAll() {
    PlayerState &ps = _players[0];
    ps.weapons.fill(true);
    ps.keys.fill(true);
    if (!ps.backpack) {
        for (int &m : ps.maxAmmo)
            m *= 2;
        ps.backpack = true;
    }
    ps.ammo = ps.maxAmmo;
    ps.armor = 200;
    ps.armorClass = 2;
    tell(0, "Every weapon, all the ammo, all the keys.");
}

void World::killAll() {
    int killed = 0;
    for (size_t i = _players.size(); i < _actors.size(); ++i) {
        const Actor &a = _actors[i];
        if (!(a.flags & (actorflag::kRemoved | actorflag::kCorpse)) && _catalog[a.def].kind == ThingKind::kMonster) {
            damage(int(i), kNone, 0, a.health + 1);
            ++killed;
        }
    }
    tell(0, std::to_string(killed) + " monsters killed.");
    const Vec2 from = _actors[0].prevPos;
    fireDeaths();
    // A killed wall's teleport, between ticks, jumps the view as one in a tick does.
    if (_actors[0].prevPos != from)
        keepPrevious();
}

namespace {

// FNV-1a over 32-bit words: floats by their bits, so a last-bit difference counts.
struct Fnv {
    uint32_t h = 2166136261u;
    void add(uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            h ^= (v >> (8 * i)) & 0xffu;
            h *= 16777619u;
        }
    }
    void add(int v) { add(uint32_t(v)); }
    void add(bool v) { add(uint32_t(v)); }
    void add(float v) { add(std::bit_cast<uint32_t>(v)); }
    void add(Vec2 v) {
        add(v.x);
        add(v.y);
    }
    template<typename T, size_t N>
    void add(const std::array<T, N> &a) {
        for (const T &v : a)
            add(v);
    }
};

} // namespace

uint32_t World::checksum() const {
    Fnv f;
    f.add(_time);
    f.add(_rng.state);
    f.add(int(_exit));
    for (const Actor &a : _actors) {
        f.add(a.flags);
        if (a.flags & actorflag::kRemoved)
            continue;
        f.add(a.def);
        f.add(a.state);
        f.add(a.tics);
        f.add(a.pos);
        f.add(a.vel);
        f.add(a.z);
        f.add(a.velZ);
        f.add(a.angle);
        f.add(a.health);
        f.add(a.target);
        f.add(a.reaction);
        f.add(a.moveDir);
        f.add(a.threshold);
        f.add(a.tag);
    }
    for (const PlayerState &p : _players) {
        f.add(p.armor);
        f.add(p.armorClass);
        f.add(p.ammo);
        f.add(p.weapons);
        f.add(p.keys);
        f.add(p.weapon);
        f.add(p.pendingWeapon);
        f.add(p.cooldown);
        f.add(p.refire);
        f.add(p.suitTics);
        f.add(p.shieldTics);
        f.add(p.gogglesTics);
        f.add(p.cloakTics);
        f.add(p.charge);
        f.add(p.chargeTics);
        f.add(p.helped);
        f.add(p.harmed);
        f.add(p.score);
        f.add(p.lives);
        for (const Carried &c : p.pack) {
            f.add(c.def);
            f.add(c.count);
        }
        f.add(p.chosen);
        f.add(p.air);
        f.add(p.viewHeight);
        f.add(p.pitch);
        f.add(p.floorDamage);
        f.add(p.deadTics);
        f.add(p.kills);
        f.add(p.frags);
    }
    for (const int v : _variables)
        f.add(v);
    for (const ScriptRun &r : _runs) {
        f.add(r.handler);
        f.add(r.step);
        f.add(r.wait);
    }
    for (const Sector &s : _level.sectors) {
        // Not its light: steadied lights are a machine's own option, and only drawn.
        f.add(s.floorZ);
        f.add(s.ceilZ);
        f.add(s.flags);
    }
    for (const Wall &w : _level.walls) {
        // Not whether it's been seen: the view marks it, on the machine it's drawn on.
        f.add(w.flags & ~wallflag::kMapped);
        f.add(int(w.special.action));
        f.add(w.health);
    }
    for (const Mover &m : _movers) {
        f.add(m.sector);
        f.add(m.target);
        f.add(m.direction);
        f.add(m.wait);
    }
    // Where push walls have gone, and how far each still goes.
    for (const Vec2 &v : _level.vertices)
        f.add(v);
    for (const Push &p : _pushes)
        f.add(p.left);
    f.add(uint32_t(_comebacks.size()));
    return f.h;
}

namespace {

void syncFloat(Serializer &s, float &v) {
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof bits);
    s.syncAsUint32(bits);
    std::memcpy(&v, &bits, sizeof bits);
}

// Whether the save has what came in its `version`: a Serializer's 0, as one starts, is the latest (saves.cpp's).
bool since(const Serializer &s, uint32_t version) {
    return s.version() == 0 || s.version() >= version;
}

void syncVec(Serializer &s, Vec2 &v) {
    syncFloat(s, v.x);
    syncFloat(s, v.y);
}

// Its numbers are checked once loaded, by loadedInRange().
void syncSpecial(Serializer &s, Special &sp) {
    s.syncAsInt(sp.trigger, 1);
    s.syncAsInt(sp.action, 1);
    s.syncAsInt(sp.key, 1);
    syncFloat(s, sp.speed);
    syncFloat(s, sp.wait);
    s.syncAsInt(sp.to, 1);
    syncFloat(s, sp.by);
    s.syncAsInt(sp.monsters, 1);
}

template<typename T, size_t N>
void syncInts(Serializer &s, std::array<T, N> &values) {
    for (T &v : values) {
        int i = int(v);
        s.syncAsInt(i, 4);
        v = T(i);
    }
}

} // namespace

void World::sync(Serializer &s) {
    s.syncAsUint32(_time);
    s.syncAsUint32(_rng.state);
    s.syncAsInt(_skill, 1);
    s.syncAsInt(_totalKills, 4);
    s.syncAsInt(_totalItems, 4);
    s.syncAsInt(_totalSecrets, 4);
    // Older saves are of one player.
    uint32_t players = uint32_t(_players.size());
    if (since(s, 11)) {
        s.syncAsInt(_rules.mode, 1);
        s.syncAsUint32(players);
        s.syncAsBool(_rules.monsters);
        s.syncAsInt(_rules.fragLimit, 4);
        s.syncAsInt(_rules.timeLimit, 4);
        if (since(s, 13))
            s.syncAsBool(_rules.classic);
        else if (s.isLoading())
            _rules.classic = false;
    } else if (s.isLoading()) {
        _rules = GameRules();
        players = 1;
    }
    if (s.isLoading()) {
        if (players < 1 || players > uint32_t(kMaxPlayers) ||
            !(_rules.mode == PlayMode::kSingle || _rules.mode == PlayMode::kCoop ||
              _rules.mode == PlayMode::kDeathmatch) ||
            (_rules.mode == PlayMode::kSingle && players != 1) || _rules.fragLimit < 0 || _rules.timeLimit < 0) {
            s.fail();
            return;
        }
        _rules.players = int(players);
        _players.assign(players, PlayerState());
    }

    // The map as play has changed it: heights, lights, switches, specials used up. Routes go with the heights.
    _routes.clear();
    s.syncCount(uint32_t(_level.sectors.size()));
    for (size_t i = 0; i < _level.sectors.size() && !s.err(); ++i) {
        Sector &sec = _level.sectors[i];
        syncFloat(s, sec.floorZ);
        syncFloat(s, sec.ceilZ);
        s.syncAsInt(sec.light, 2);
        s.syncAsInt(_baseLight[i], 2);
        s.syncAsUint32(sec.flags);
        s.syncAsInt(_floorMover[i], 4);
        s.syncAsInt(_ceilMover[i], 4);
        s.syncAsInt(_noise[i], 4);
        if (since(s, 8))
            syncVec(s, _noiseFrom[i]);
        else if (s.isLoading())
            _noise[i] = 0; // heard, but not where from
        if (since(s, 11))
            s.syncAsInt(_noiseBy[i], 1);
        else if (s.isLoading())
            _noiseBy[i] = 0;
    }
    // Textures by name: what the project's textures/ holds, and so their numbers, can change between saving
    // and loading. One gone since leaves the side as the map has it.
    std::vector<std::string> textureNames;
    if (!s.isLoading())
        for (int i = 0; i < _textures.size(); ++i)
            textureNames.push_back(_textures.name(i));
    s.syncVector(textureNames, [](Serializer &s, std::string &name) { s.syncString(name); });
    const auto syncTexture = [&](int &texture) {
        int stored = texture;
        s.syncAsInt(stored, 4);
        if (!s.isLoading() || s.err())
            return;
        if (stored < kNone || stored >= int(textureNames.size())) {
            s.fail();
            return;
        }
        const int now = stored == kNone ? kNone : _textures.find(textureNames[size_t(stored)]);
        if (stored == kNone || now != kNone)
            texture = now;
    };
    s.syncCount(uint32_t(_level.walls.size()));
    for (Wall &w : _level.walls) {
        if (s.err())
            break;
        s.syncAsUint32(w.flags);
        syncSpecial(s, w.special);
        s.syncAsInt(w.tag, 4);
        for (Side *side : {&w.frontSide, &w.backSide}) {
            syncTexture(side->upper);
            syncTexture(side->middle);
            syncTexture(side->lower);
            syncFloat(s, side->offsetX);
        }
    }
    s.syncVector(_movers, [](Serializer &s, Mover &m) {
        s.syncAsInt(m.kind, 1);
        s.syncAsInt(m.sector, 4);
        s.syncAsBool(m.ceiling);
        syncFloat(s, m.target);
        syncFloat(s, m.low);
        syncFloat(s, m.high);
        syncFloat(s, m.speed);
        s.syncAsInt(m.direction, 1);
        s.syncAsInt(m.wait, 4);
        s.syncAsInt(m.hold, 4);
        s.syncAsBool(m.paused);
        s.syncAsBool(m.done);
    });
    // The corners push walls have moved, and those still going: version 12 on.
    if (since(s, 12)) {
        s.syncCount(uint32_t(_level.vertices.size()));
        bool moved = false;
        for (Vec2 &v : _level.vertices) {
            const Vec2 was = v;
            syncVec(s, v);
            moved |= v.x != was.x || v.y != was.y;
        }
        s.syncVector(_pushes, [](Serializer &s, Push &p) {
            s.syncVector(p.corners, [](Serializer &s, int &c) { s.syncAsInt(c, 4); });
            syncVec(s, p.step);
            syncFloat(s, p.left);
        });
        if (s.isLoading() && moved && !s.err())
            _level.rebuild();
    } else if (s.isLoading()) {
        _pushes.clear();
    }
    s.syncVector(_switchBacks, [](Serializer &s, SwitchBack &b) {
        s.syncAsInt(b.wall, 4);
        s.syncAsInt(b.sideSector, 4);
        s.syncAsInt(b.ticks, 4);
    });
    if (since(s, 11)) {
        s.syncVector(_comebacks, [&](Serializer &s, Comeback &c) {
            std::string name = s.isLoading() ? std::string() : _catalog[c.def].name;
            s.syncString(name);
            if (s.isLoading())
                c.def = _catalog.find(name);
            syncVec(s, c.pos);
            syncFloat(s, c.angle);
            s.syncAsInt(c.tag, 4);
            s.syncAsUint32(c.at);
            if (since(s, 12))
                s.syncAsInt(c.corpse, 4);
        });
    } else if (s.isLoading()) {
        _comebacks.clear();
    }

    uint32_t count = uint32_t(_actors.size());
    s.syncAsUint32(count);
    if (s.isLoading()) {
        if (count < players || count > 65536) {
            s.fail();
            return;
        }
        _actors.resize(count);
    }
    for (Actor &a : _actors) {
        if (s.err())
            return;
        // By name, so a project that adds a thing doesn't spoil its saves.
        std::string name = a.flags & actorflag::kRemoved ? std::string() : _catalog[a.def].name;
        s.syncString(name);
        s.syncAsUint32(a.flags);
        if (a.flags & actorflag::kRemoved)
            continue;
        if (s.isLoading()) {
            a.def = _catalog.find(name);
            if (a.def < 0) {
                s.fail();
                return;
            }
        }
        // As a place in its thing's run of states, which moves in the catalog with what things.ini makes before it.
        const ThingDef &d = _catalog[a.def];
        int place = a.state - d.firstState;
        s.syncAsInt(place, 4);
        if (s.isLoading()) {
            if (place < 0 || place >= d.stateCount) {
                s.fail();
                return;
            }
            a.state = d.firstState + place;
        }
        s.syncAsInt(a.tics, 4);
        syncVec(s, a.pos);
        syncVec(s, a.vel);
        syncFloat(s, a.z);
        syncFloat(s, a.velZ);
        syncFloat(s, a.angle);
        syncFloat(s, a.floorZ);
        syncFloat(s, a.ceilZ);
        s.syncAsInt(a.sector, 4);
        s.syncAsInt(a.health, 4);
        s.syncAsInt(a.target, 4);
        s.syncAsInt(a.owner, 4);
        s.syncAsInt(a.reaction, 4);
        s.syncAsInt(a.moveDir, 1);
        s.syncAsInt(a.moveCount, 4);
        s.syncAsInt(a.threshold, 4);
        s.syncAsInt(a.tag, 4);
        if (since(s, 8)) {
            s.syncAsBool(a.hearing);
            syncVec(s, a.heard);
        }
        if (since(s, 12)) {
            syncVec(s, a.home);
            syncFloat(s, a.homeAngle);
        } else if (s.isLoading()) {
            a.home = a.pos;
            a.homeAngle = a.angle;
        }
        if (s.isLoading()) {
            a.prevPos = a.pos;
            a.prevZ = a.z;
        }
    }

    for (PlayerState &p : _players) {
        if (s.err())
            return;
        s.syncAsInt(p.armor, 4);
        s.syncAsInt(p.armorClass, 1);
        syncInts(s, p.ammo);
        syncInts(s, p.maxAmmo);
        syncInts(s, p.weapons);
        syncInts(s, p.keys);
        s.syncAsBool(p.backpack);
        s.syncAsInt(p.weapon, 1);
        s.syncAsInt(p.pendingWeapon, 1);
        s.syncAsInt(p.switchTics, 4);
        s.syncAsInt(p.cooldown, 4);
        s.syncAsInt(p.flashTics, 4);
        s.syncAsInt(p.refire, 4);
        s.syncAsInt(p.suitTics, 4);
        s.syncAsInt(p.shieldTics, 4);
        s.syncAsBool(p.berserk);
        s.syncAsBool(p.scanner);
        s.syncAsInt(p.damageFlash, 4);
        s.syncAsInt(p.bonusFlash, 4);
        syncFloat(s, p.viewHeight);
        syncFloat(s, p.bob);
        syncFloat(s, p.bobPhase);
        syncFloat(s, p.pitch);
        syncFloat(s, p.floorDamage);
        s.syncAsInt(p.deadTics, 4);
        s.syncAsInt(p.attacker, 4);
        s.syncAsInt(p.kills, 4);
        s.syncAsInt(p.items, 4);
        s.syncAsInt(p.secrets, 4);
        s.syncString(p.message);
        s.syncAsInt(p.messageTics, 4);
        s.syncAsInt(p.terminal, 4);
        if (since(s, 10))
            s.syncAsInt(p.speaker, 4);
        s.syncAsBool(p.jumpHeld);
        if (since(s, 11))
            syncInts(s, p.frags);
        if (since(s, 12)) {
            s.syncAsInt(p.gogglesTics, 4);
            s.syncAsInt(p.cloakTics, 4);
            s.syncAsInt(p.charge, 4);
            s.syncAsInt(p.chargeTics, 4);
            s.syncAsInt(p.helped, 4);
            s.syncAsInt(p.harmed, 4);
        }
        if (since(s, 13)) {
            s.syncAsInt(p.score, 4);
            s.syncAsInt(p.lives, 1);
        }
        if (since(s, 14)) {
            uint32_t kinds = uint32_t(p.pack.size());
            s.syncAsUint32(kinds);
            if (s.isLoading()) {
                if (kinds > uint32_t(rules::kPackKinds)) {
                    s.fail();
                    return;
                }
                p.pack.resize(kinds);
            }
            for (Carried &c : p.pack) {
                std::string name = s.isLoading() ? std::string() : _catalog[c.def].name;
                s.syncString(name);
                s.syncAsInt(c.count, 1);
                if (s.isLoading())
                    c.def = _catalog.find(name);
            }
            s.syncAsInt(p.chosen, 1);
        }
        if (since(s, 15))
            s.syncAsInt(p.air, 2);
        if (s.isLoading())
            p.useHeld = true;
    }
    if (since(s, 14)) {
        // The script's runs are kept by their steps' numbers, which only the same script's text means.
        uint32_t sum = 2166136261u;
        for (const char ch : _level.script)
            sum = (sum ^ uint8_t(ch)) * 16777619u;
        uint32_t saved = sum;
        s.syncAsUint32(saved);
        uint32_t vars = uint32_t(_variables.size());
        s.syncAsUint32(vars);
        uint32_t runs = uint32_t(_runs.size());
        s.syncAsUint32(runs);
        if (s.isLoading() && (saved != sum || vars != _script.variables.size() || runs > _script.handlers.size())) {
            s.fail();
            return;
        }
        for (int &v : _variables)
            s.syncAsInt(v, 4);
        if (s.isLoading())
            _runs.resize(runs);
        for (ScriptRun &r : _runs) {
            s.syncAsInt(r.handler, 2);
            s.syncAsInt(r.step, 4);
            s.syncAsInt(r.wait, 4);
        }
    }
    if (since(s, 16)) {
        uint32_t marks = uint32_t(_marks.size());
        s.syncAsUint32(marks);
        s.syncAsUint32(_markCount);
        if (s.isLoading() && marks > uint32_t(rules::kMarksMost)) {
            s.fail();
            return;
        }
        if (s.isLoading())
            _marks.resize(marks);
        for (WallMark &m : _marks) {
            s.syncAsInt(m.wall, 4);
            s.syncAsBool(m.back);
            int part = m.part;
            int kind = m.kind;
            s.syncAsInt(part, 1);
            s.syncAsInt(kind, 1);
            m.part = WallMark::Part(part);
            m.kind = WallMark::Kind(kind);
            syncFloat(s, m.along);
            syncFloat(s, m.height);
            syncFloat(s, m.radius);
            s.syncAsUint32(m.seed);
        }
    }
    // The damage each wall that breaks can still take; an older save's are as the map has them.
    if (since(s, 17))
        for (Wall &w : _level.walls)
            s.syncAsInt(w.health, 2);
    s.syncAsBool(god);
    s.syncAsBool(noclip);
    if (s.isLoading() && !s.err() && !loadedInRange())
        s.fail();
    if (s.isLoading()) {
        _sounds.clear();
        keepPrevious();
    }
}

bool World::loadedInRange() const {
    const auto in = [](int value, int low, int end) { return value >= low && value < end; };
    const int sectors = int(_level.sectors.size());
    const int movers = int(_movers.size());
    const int actors = int(_actors.size());
    for (size_t i = 0; i < _level.sectors.size(); ++i)
        if (!in(_floorMover[i], kNone, movers) || !in(_ceilMover[i], kNone, movers))
            return false;
    for (const Mover &m : _movers)
        if (!in(m.sector, 0, sectors) || !in(int(m.kind), Mover::kDoor, Mover::kElevator + 1) ||
            !in(m.direction, -1, 2) || !(m.speed > 0 && m.speed <= kMaxSpecialSpeed / float(kTicRate)) ||
            !in(m.hold, 0, int(kMaxSpecialWait) * kTicRate + 1) || !in(m.wait, -1, m.hold + 1))
            return false;
    for (const SwitchBack &b : _switchBacks)
        if (!in(b.wall, 0, int(_level.walls.size())) || !in(b.sideSector, kNone, sectors))
            return false;
    for (const Push &p : _pushes) {
        if (p.corners.empty() || !(p.left >= 0 && p.left <= kMaxSpecialBy) || !std::isfinite(p.step.x) ||
            !std::isfinite(p.step.y) || length(p.step) > kMaxSpecialSpeed / float(kTicRate) || length(p.step) <= 0)
            return false;
        for (const int c : p.corners)
            if (!in(c, 0, int(_level.vertices.size())))
                return false;
    }
    for (const Vec2 &v : _level.vertices)
        if (!(std::fabs(v.x) <= kMaxCoordinate && std::fabs(v.y) <= kMaxCoordinate))
            return false;
    for (const Wall &w : _level.walls) {
        const Special &sp = w.special;
        if (!in(int(sp.trigger), 0, int(Trigger::kCount)) || !in(int(sp.action), 0, int(Action::kCount)) ||
            !in(int(sp.key), 0, int(KeyColor::kCount)) || !validSpeed(sp.speed) || !validWait(sp.wait))
            return false;
    }
    for (const ScriptRun &r : _runs) {
        if (!in(r.handler, 0, int(_script.handlers.size())))
            return false;
        const ScriptHandler &h = _script.handlers[size_t(r.handler)];
        if (!in(r.step, 0, int(h.steps.size()) + 1) || !in(r.wait, 0, 3600 * kTicRate + 1))
            return false;
    }
    for (const int v : _variables)
        if (!in(v, -rules::kScriptMost, rules::kScriptMost + 1))
            return false;
    for (const Wall &w : _level.walls)
        if (!in(w.health, 0, (w.twoSided() ? w.strength : 0) + 1))
            return false;
    for (const WallMark &m : _marks)
        if (!in(m.wall, 0, int(_level.walls.size())) || !in(m.part, WallMark::kUpper, WallMark::kLower + 1) ||
            !in(m.kind, WallMark::kHole, WallMark::kScorch + 1) || !(m.along >= 0 && m.along <= 2 * kMaxCoordinate) ||
            !(std::fabs(m.height) <= 2 * kMaxCoordinate) || !(m.radius > 0 && m.radius <= rules::kScorchMost))
            return false;
    for (const PlayerState &p : _players) {
        if (!in(p.chosen, 0, std::max(1, int(p.pack.size()))) || !in(p.air, 0, rules::kAirTics + 1))
            return false;
        for (const Carried &c : p.pack)
            if (!in(c.def, 0, int(_catalog.defs().size())) || !_catalog[c.def].carried ||
                !in(c.count, 1, rules::kPackMost + 1))
                return false;
    }
    for (const Actor &a : _actors) {
        if (a.flags & actorflag::kRemoved)
            continue;
        if (!in(a.state, 0, int(_catalog.states().size())) || !in(a.def, 0, int(_catalog.defs().size())) ||
            !in(a.sector, kNone, sectors) || !in(a.target, kNone, actors) || !in(a.owner, kNone, actors) ||
            !in(a.moveDir, 0, 9))
            return false;
    }
    // Only a player crouches: anything else so would be shorter than its thing, and pass where it can't.
    for (size_t i = size_t(players()); i < _actors.size(); ++i)
        if (_actors[i].flags & actorflag::kCrouched)
            return false;

    // Every float a number, and none so far out that a tick would never be done with it: wrapAngle turns an
    // angle back a turn at a time, a move goes in steps of the thing's size, and the wall grid counts its cells
    // in an int. Play comes nowhere near: a map's angles and heights are under 1e7, and a float stops taking a
    // tick's steps long before 1e10 from 0.
    constexpr float kFarAngle = 1e6f;  // radians
    constexpr float kFastest = 1e4f;   // map units a tick: a fall the height of a map is under 4000
    constexpr float kFarPlace = 1e10f; // map units from 0
    const auto numbers = [](std::initializer_list<float> values) {
        return std::all_of(values.begin(), values.end(), [](float v) { return std::isfinite(v); });
    };
    const auto within = [](float v, float most) { return std::fabs(v) <= most; };
    for (const Sector &sec : _level.sectors)
        if (!numbers({sec.floorZ, sec.ceilZ}))
            return false;
    for (const Wall &w : _level.walls)
        if (!numbers({w.frontSide.offsetX, w.backSide.offsetX}))
            return false;
    for (const Mover &m : _movers)
        if (!numbers({m.target, m.low, m.high}))
            return false;
    for (const Actor &a : _actors)
        if (!(a.flags & actorflag::kRemoved) &&
            !(numbers({a.z, a.floorZ, a.ceilZ}) && within(a.angle, kFarAngle) && within(a.vel.x, kFastest) &&
              within(a.vel.y, kFastest) && within(a.velZ, kFastest) && within(a.pos.x, kFarPlace) &&
              within(a.pos.y, kFarPlace)))
            return false;
    for (const int by : _noiseBy)
        if (!in(by, 0, players()))
            return false;
    for (const Comeback &c : _comebacks)
        if (!in(c.def, 0, int(_catalog.defs().size())) || !numbers({c.angle}) || !within(c.pos.x, kFarPlace) ||
            !within(c.pos.y, kFarPlace) || !in(c.corpse, kNone, actors))
            return false;
    for (const Actor &a : _actors)
        if (!(a.flags & actorflag::kRemoved) &&
            !(numbers({a.homeAngle}) && within(a.home.x, kFarPlace) && within(a.home.y, kFarPlace)))
            return false;
    for (int i = 0; i < players(); ++i) {
        const Actor &a = _actors[size_t(i)];
        const PlayerState &p = _players[size_t(i)];
        if (a.flags & actorflag::kRemoved || a.def != _defPlayer)
            return false;
        if (!in(p.charge, 0, 101) || !in(p.chargeTics, 0, 3601) || !in(p.helped, 0, actors + 1) ||
            !in(p.harmed, 0, actors + 1) || !in(p.score, 0, rules::kMostScore + 1) ||
            !in(p.lives, 1, rules::kMostLives + 1))
            return false;
        if (!numbers({p.viewHeight, p.bob, p.bobPhase}) || !within(p.pitch, rules::kMaxPitch) ||
            !(p.floorDamage >= 0 && p.floorDamage < 1))
            return false;
        if (!(in(p.weapon, 0, kWeapons) && in(p.pendingWeapon, -1, kWeapons) && in(p.attacker, kNone, actors) &&
              in(p.armorClass, 0, 3) && p.terminal >= 0 && (p.speaker == kNone || in(p.speaker, players(), actors))))
            return false;
    }
    return true;
}

} // namespace reluva::strata
