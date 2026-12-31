// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/game/world.h"

#include "common/maths.h"
#include "common/random.h"
#include "common/serializer.h"
#include "engines/strata/game/world_rules.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>

namespace reluva::strata {

namespace {

constexpr const char *kSkillNames[kSkills] = {"Trainee", "Easy going", "Standard issue", "Hardened", "Relentless"};

} // namespace

const char *skillName(int skill) {
    return kSkillNames[std::clamp(skill, 0, kSkills - 1)];
}

uint32_t skillFlag(int skill) {
    return skill <= kEasy ? thingflag::kEasy : skill == kStandard ? thingflag::kMedium : thingflag::kHard;
}

bool doublesAmmo(int skill) {
    return skill == kTrainee || skill == kRelentless;
}

World::World(Level &level, const ThingCatalog &catalog, const TextureSet &textures, int skill,
             const Inventory &inventory, uint32_t seed)
    : _level(level), _catalog(catalog), _textures(textures), _skill(std::clamp(skill, 0, kSkills - 1)) {
    _rng.state = seed ? seed : 1;
    const size_t sectors = level.sectors.size();
    _floorMover.assign(sectors, kNone);
    _ceilMover.assign(sectors, kNone);
    _noise.assign(sectors, 0);
    _noiseFrom.assign(sectors, {});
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
    for (size_t w = 0; w < level.walls.size(); ++w)
        if (level.walls[w].special.action == Action::kScroll)
            _scrollSpeed[w] = specialSpeed(level.walls[w].special);

    _defPlayer = catalog.find("player1");
    _defPuff = catalog.find("puff");
    _defBlood = catalog.find("blood");
    _defFog = catalog.find("telefog");

    // The player first, so they're actor 0 whatever the map's order.
    const auto start =
        std::find_if(level.things.begin(), level.things.end(), [](const Thing &t) { return t.type == "player1"; });
    Vec2 pos;
    float angle = 0;
    if (start != level.things.end()) {
        pos = start->pos;
        angle = radians(start->angle);
    } else if (!level.sectors.empty()) {
        pos = (level.sectors[0].bounds.min + level.sectors[0].bounds.max) * 0.5f;
    }
    spawn(_defPlayer, pos, rules::kOnFloor, angle);
    carry(inventory);

    const uint32_t bit = skillFlag(_skill);
    for (const Thing &t : level.things) {
        if (t.type == "player1" || !(t.flags & bit))
            continue;
        const int def = catalog.find(t.type);
        if (def < 0)
            continue;
        const ThingDef &d = catalog[def];
        if (d.kind == ThingKind::kPlayerStart || d.kind == ThingKind::kTeleportDest)
            continue;
        const int i = spawn(def, t.pos, rules::kOnFloor, radians(t.angle));
        Actor &a = _actors[size_t(i)];
        a.tag = t.tag;
        if (t.flags & thingflag::kAmbush)
            a.flags |= actorflag::kAmbush;
        if (d.flags & defflag::kCountKill)
            ++_totalKills;
        if (d.flags & defflag::kCountItem)
            ++_totalItems;
    }
    enterSector(_actors[0].sector);
    keepPrevious();
}

int World::spawn(int def, Vec2 pos, float z, float angle) {
    size_t slot = _actors.size();
    for (size_t i = 1; i < _actors.size(); ++i)
        if (_actors[i].flags & actorflag::kRemoved) {
            slot = i;
            break;
        }
    if (slot == _actors.size())
        _actors.emplace_back();
    Actor &a = _actors[slot];
    a = Actor();
    const ThingDef &d = _catalog[def];
    a.def = def;
    a.pos = a.prevPos = pos;
    a.angle = angle;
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
    return int(slot);
}

void World::remove(int actor) {
    if (actor == 0)
        return;
    _actors[size_t(actor)].flags = actorflag::kRemoved;
    for (Actor &a : _actors) {
        if (a.target == actor)
            a.target = kNone;
        if (a.owner == actor)
            a.owner = kNone;
    }
    if (_player.attacker == actor)
        _player.attacker = kNone;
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
            _time + 1 - uint32_t(heard) <= rules::kNoiseTics && _actors[0].health > 0) {
            a.target = 0;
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
        const float slope = (t.z + _catalog[t.def].height * 0.5f - eye) / distance;
        // A cloaked target is harder to hit.
        const float spread = _catalog[t.def].flags & defflag::kShadow ? d.spread * 2 : d.spread;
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
            const float slope = (t.z + _catalog[t.def].height * 0.5f - eye) / distance;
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
        break;
    }
    case Act::kPain:
        cry(d.painSound, actor);
        break;
    }
}

void World::tick(const TickInput &input) {
    ++_time;
    keepPrevious();
    _viewJumped = false;
    const Vec2 from = _actors[0].prevPos;
    tickPlayer(input);
    for (size_t i = 1; i < _actors.size(); ++i)
        if (!(_actors[i].flags & actorflag::kRemoved))
            tickActor(int(i));
    tickMovers();
    tickSectors();
    fireDeaths();
    // Dying starts the map again, so an exit the player set off this tick before dying counts for nothing.
    if (_actors[0].health <= 0)
        _exit = Exit::kNone;
    // Only a teleport moves the player's previous place in a tick: the view jumps, so all of it is drawn
    // as the tick left it.
    if (_actors[0].prevPos != from)
        keepPrevious();
}

void World::keepPrevious() {
    for (Actor &a : _actors) {
        a.prevPos = a.pos;
        a.prevZ = a.z;
    }
    _player.prevAngle = _actors[0].angle;
    _player.prevPitch = _player.pitch;
    _player.prevViewZ = viewZ();
    _viewJumped = true;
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

float World::viewZ() const {
    const Actor &p = _actors[0];
    const float bob = maths::sin(_player.bobPhase) * _player.bob * 0.5f * viewBob;
    return std::min(p.z + _player.viewHeight + bob, p.ceilZ - 4);
}

void World::tickPlayer(const TickInput &input) {
    Actor &p = _actors[0];
    PlayerState &ps = _player;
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

    if (p.health <= 0) {
        ++ps.deadTics;
        ps.viewHeight = std::max(rules::kDeadViewHeight, ps.viewHeight - 1);
        ps.bob = 0;
        if (ps.attacker != kNone) {
            const Vec2 to = _actors[size_t(ps.attacker)].pos - p.pos;
            p.angle += std::clamp(wrapAngle(angleOf(to) - p.angle), -0.05f, 0.05f);
        }
        const bool press = input.use || input.fire;
        if (ps.deadTics > kTicRate && press && !ps.useHeld)
            _restart = true;
        ps.useHeld = press;
        moveActor(0);
        zMovement(0);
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
    const float speed = input.run ? rules::kRunSpeed : rules::kWalkSpeed;
    const bool onFloor = p.flags & actorflag::kOnFloor;
    const float control = onFloor || noclip ? 1.0f : rules::kAirControl;
    p.vel += wish * (speed * (1 - rules::kFriction) * control);

    if (input.jump && !ps.jumpHeld && onFloor && !noclip) {
        p.velZ = rules::kJumpSpeed;
        p.flags &= ~actorflag::kOnFloor;
    }
    ps.jumpHeld = input.jump;

    moveActor(0);
    if (noclip) {
        p.z = std::clamp(p.z, p.floorZ, std::max(p.floorZ, p.ceilZ - rules::kPlayerHeight));
        p.velZ = 0;
    } else {
        zMovement(0);
    }

    // The eye eases back after a landing or a step up.
    ps.viewHeight += (rules::kViewHeight - ps.viewHeight) * 0.18f;
    if (std::fabs(ps.viewHeight - rules::kViewHeight) < 0.05f)
        ps.viewHeight = rules::kViewHeight;
    const float moving = length(p.vel);
    ps.bob = (p.flags & actorflag::kOnFloor) ? std::min(moving * moving * 0.08f, rules::kMaxBob) : ps.bob * 0.9f;
    ps.bobPhase = std::fmod(ps.bobPhase + 2 * kPi / 34, 2 * kPi);

    if (input.use && !ps.useHeld && !ps.terminal)
        useLines();
    ps.useHeld = input.use;

    tickWeapon(input);
    touchPickups();

    const Sector *here = p.sector != kNone ? &_level.sectors[size_t(p.sector)] : nullptr;
    if (here && here->damage > 0 && p.z <= p.floorZ + 0.5f && ps.suitTics == 0) {
        ps.floorDamage += float(here->damage) / kTicRate;
        if (ps.floorDamage >= 1) {
            const int hurt = int(ps.floorDamage);
            ps.floorDamage -= float(hurt);
            damage(0, kNone, kNone, hurt);
        }
    }
}

bool World::hasAmmoFor(int weapon) const {
    const WeaponDef &w = _catalog.weapon(weapon);
    return w.ammo < 0 || _player.ammo[size_t(w.ammo)] >= w.perShot;
}

void World::bestWeapon() {
    // The launcher is left out: it's not a weapon to be handed by surprise.
    for (int w : {kPlasmaGun, kRifle, kScattergun, kPistol, kFist})
        if (_player.weapons[size_t(w)] && hasAmmoFor(w)) {
            if (w != _player.weapon) {
                _player.pendingWeapon = w;
                _player.switchTics = rules::kSwitchTics;
            }
            return;
        }
}

void World::tickWeapon(const TickInput &input) {
    PlayerState &ps = _player;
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
            sound(Sound::kWeaponUp, 0);
        }
        return;
    }
    if (!input.fire) {
        ps.refire = 0;
        return;
    }
    if (ps.cooldown > 0)
        return;
    if (!hasAmmoFor(ps.weapon)) {
        bestWeapon();
        return;
    }
    fireWeapon();
    ++ps.refire;
}

void World::fireWeapon() {
    PlayerState &ps = _player;
    Actor &p = _actors[0];
    const WeaponDef &w = _catalog.weapon(ps.weapon);
    if (w.ammo >= 0)
        ps.ammo[size_t(w.ammo)] -= w.perShot;
    ps.cooldown = w.cooldown;
    ps.flashTics = w.flash;
    noiseAlert(0, ps.weapon == kFist ? rules::kFistReach : rules::kShotReach);

    int victim = kNone;
    float slope = aimSlope(0, p.angle, rules::kHitscanRange, victim);
    if (victim == kNone)
        slope = ps.pitch * rules::kPitchSlope;
    if (w.melee) {
        int hurt = random::between(_rng, w.damageMin, w.damageMax);
        if (ps.berserk)
            hurt *= w.berserk;
        int near = kNone;
        const float meleeSlope = aimSlope(0, p.angle, rules::kMeleeRange, near);
        const Trace t = trace(0, p.pos, p.z + rules::kPlayerHeight * 0.6f, p.angle, near != kNone ? meleeSlope : slope,
                              rules::kMeleeRange);
        if (t.actor != kNone) {
            sound(w.sound, 0);
            p.angle = angleOf(_actors[size_t(t.actor)].pos - p.pos);
        }
        hitscan(0, p.angle, near != kNone ? meleeSlope : slope, rules::kMeleeRange, hurt);
        return;
    }
    sound(w.sound, 0);
    // Held down, the trigger fires wilder shot by shot.
    const float spread = w.spread + w.refireSpread * float(std::min(ps.refire, w.refireShots));
    const bool aimed = (w.spread > 0 || w.refireSpread > 0) && !(w.steadyFirst && ps.refire == 0);
    for (int i = 0; i < w.pellets; ++i) {
        float angle = p.angle;
        if (aimed)
            angle += random::between(_rng, -spread, spread);
        if (!w.projectile.empty()) {
            fireProjectile(0, w.projectile, angle, slope);
            continue;
        }
        const int hurt = random::between(_rng, w.damageMin, w.damageMax);
        hitscan(0, angle, slope, rules::kHitscanRange, hurt);
    }
}

void World::touchPickups() {
    const Actor &p = _actors[0];
    for (size_t i = 1; i < _actors.size(); ++i) {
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
        if (!givePickup(a))
            continue;
        if (d.flags & defflag::kCountItem)
            ++_player.items;
        message(d.message);
        _player.bonusFlash = std::min(_player.bonusFlash + 10, 30);
        const bool power = d.pickup == Pickup::kSuit || d.pickup == Pickup::kMap || d.pickup == Pickup::kShield ||
                           d.pickup == Pickup::kBerserk;
        sound(d.pickup == Pickup::kWeapon ? Sound::kWeaponUp : power ? Sound::kPowerup : Sound::kItem, 0);
        remove(int(i));
    }
}

bool World::givePickup(const Actor &item) {
    const ThingDef &d = _catalog[item.def];
    Actor &p = _actors[0];
    PlayerState &ps = _player;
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

void World::message(std::string text) {
    if (text.empty())
        return;
    _player.message = std::move(text);
    _player.messageTics = rules::kMessageTics;
}

void World::sound(Sound s, int actor) {
    if (s == Sound::kNone)
        return;
    _sounds.push_back({s, _actors[size_t(actor)].pos, actor, actor == 0});
}

void World::cry(Sound s, int actor) {
    if (s != Sound::kNone)
        _sounds.push_back({s, _actors[size_t(actor)].pos, actor, actor == 0, true});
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

Inventory World::inventory() const {
    Inventory inv;
    inv.health = std::max(1, _actors[0].health);
    inv.armor = _player.armor;
    inv.armorClass = _player.armorClass;
    inv.ammo = _player.ammo;
    inv.maxAmmo = _player.maxAmmo;
    inv.weapons = _player.weapons;
    inv.backpack = _player.backpack;
    inv.weapon = _player.pendingWeapon >= 0 ? _player.pendingWeapon : _player.weapon;
    return inv;
}

void World::carry(const Inventory &inventory) {
    _actors[0].health = inventory.health;
    _player.armor = inventory.armor;
    _player.armorClass = inventory.armorClass;
    _player.ammo = inventory.ammo;
    _player.maxAmmo = inventory.maxAmmo;
    _player.weapons = inventory.weapons;
    _player.backpack = inventory.backpack;
    _player.weapon = inventory.weapons[size_t(inventory.weapon)] ? inventory.weapon : kFist;
    _player.pendingWeapon = -1;
}

bool World::arrive(int tag) {
    const auto dest = std::find_if(_level.things.begin(), _level.things.end(),
                                   [&](const Thing &t) { return t.type == "teleport_dest" && t.tag == tag; });
    if (dest == _level.things.end() || _level.sectorAt(dest->pos) == kNone)
        return false;
    placePlayer(dest->pos, radians(dest->angle));
    return true;
}

void World::holdUse() {
    _player.useHeld = true;
}

void World::placePlayer(Vec2 pos, float angle) {
    Actor &p = _actors[0];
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
    _player.weapons.fill(true);
    _player.keys.fill(true);
    if (!_player.backpack) {
        for (int &m : _player.maxAmmo)
            m *= 2;
        _player.backpack = true;
    }
    _player.ammo = _player.maxAmmo;
    _player.armor = 200;
    _player.armorClass = 2;
    message("Every weapon, all the ammo, all the keys.");
}

void World::killAll() {
    int killed = 0;
    for (size_t i = 1; i < _actors.size(); ++i) {
        const Actor &a = _actors[i];
        if (!(a.flags & (actorflag::kRemoved | actorflag::kCorpse)) && _catalog[a.def].kind == ThingKind::kMonster) {
            damage(int(i), kNone, 0, a.health + 1);
            ++killed;
        }
    }
    message(std::to_string(killed) + " monsters killed.");
    const Vec2 from = _actors[0].prevPos;
    fireDeaths();
    // A killed wall's teleport, between ticks, jumps the view as one in a tick does.
    if (_actors[0].prevPos != from)
        keepPrevious();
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
    s.syncVector(_switchBacks, [](Serializer &s, SwitchBack &b) {
        s.syncAsInt(b.wall, 4);
        s.syncAsInt(b.sideSector, 4);
        s.syncAsInt(b.ticks, 4);
    });

    uint32_t count = uint32_t(_actors.size());
    s.syncAsUint32(count);
    if (s.isLoading()) {
        if (count == 0 || count > 65536) {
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
        if (s.isLoading()) {
            a.prevPos = a.pos;
            a.prevZ = a.z;
        }
    }

    PlayerState &p = _player;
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
    s.syncAsBool(god);
    s.syncAsBool(noclip);
    if (s.isLoading() && !s.err() && !loadedInRange())
        s.fail();
    if (s.isLoading()) {
        p.useHeld = true;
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
    for (const Wall &w : _level.walls) {
        const Special &sp = w.special;
        if (!in(int(sp.trigger), 0, int(Trigger::kCount)) || !in(int(sp.action), 0, int(Action::kCount)) ||
            !in(int(sp.key), 0, int(KeyColor::kCount)) || !validSpeed(sp.speed) || !validWait(sp.wait))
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
    if (!numbers({_player.viewHeight, _player.bob, _player.bobPhase}) || !within(_player.pitch, rules::kMaxPitch) ||
        !(_player.floorDamage >= 0 && _player.floorDamage < 1))
        return false;

    if (_actors.front().flags & actorflag::kRemoved || _actors.front().def != _defPlayer)
        return false;
    const PlayerState &p = _player;
    return in(p.weapon, 0, kWeapons) && in(p.pendingWeapon, -1, kWeapons) && in(p.attacker, kNone, actors) &&
           in(p.armorClass, 0, 3) && p.terminal >= 0 && (p.speaker == kNone || in(p.speaker, 1, actors));
}

} // namespace reluva::strata
