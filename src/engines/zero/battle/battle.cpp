// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/battle.h"

#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kAimReach = 200;
constexpr float kMiddle = 0.55f; // of a soldier, from the ground up
constexpr float kVehicleShove = 0.2f;
constexpr float kForgotten = 10; // seconds after a vehicle broke

// Where a way first comes within `radius` of the line from `low` to `high`,
// as a fraction of it; above 1 where it doesn't.
float meetsRound(const gfx::Vec3 &from, const gfx::Vec3 &way, const gfx::Vec3 &low, const gfx::Vec3 &high,
                 float radius) {
    constexpr float kNever = 2;
    float best = kNever;
    const auto ball = [&](const gfx::Vec3 &centre) {
        const gfx::Vec3 to = minus(from, centre);
        const float a = dot(way, way);
        const float b = dot(to, way);
        const float c = dot(to, to) - radius * radius;
        if (c <= 0) {
            best = 0;
            return;
        }
        const float inside = b * b - a * c;
        if (a <= 0 || inside < 0)
            return;
        if (const float at = (-b - std::sqrt(inside)) / a; at >= 0)
            best = std::min(best, at);
    };
    ball(low);
    ball(high);
    const gfx::Vec3 line = minus(high, low);
    const float size = length(line);
    if (size < 1e-4f)
        return best;
    const gfx::Vec3 axis = times(line, 1 / size);
    const gfx::Vec3 to = minus(from, low);
    const gfx::Vec3 across = along(way, axis, -dot(way, axis));
    const gfx::Vec3 off = along(to, axis, -dot(to, axis));
    const float a = dot(across, across);
    const float b = dot(off, across);
    const float c = dot(off, off) - radius * radius;
    const auto within = [&](float at) {
        const float along = dot(to, axis) + dot(way, axis) * at;
        return along >= 0 && along <= size;
    };
    if (c <= 0 && within(0))
        return 0;
    const float inside = b * b - a * c;
    if (a > 0 && inside >= 0)
        if (const float at = (-b - std::sqrt(inside)) / a; at >= 0 && within(at))
            best = std::min(best, at);
    return best;
}

// The nearest place to `point` on a part's middle line.
gfx::Vec3 nearestOn(const BodyPart &part, const gfx::Vec3 &point) {
    const gfx::Vec3 line = minus(part.high, part.low);
    const float size = dot(line, line);
    const float at = size > 0 ? std::clamp(dot(minus(point, part.low), line) / size, 0.0f, 1.0f) : 0;
    return along(part.low, line, at);
}

gfx::Vec3 middleOfBody(const Soldier &body) {
    gfx::Vec3 out = body.place();
    out[1] += body.height() * kMiddle;
    return out;
}

} // namespace

const Weapon *Fighter::shown() const {
    return held[0] >= 0 ? &weapons[size_t(held[0])].weapon : nullptr;
}

const Weapon *Fighter::shield() const {
    for (const Carried &carried : weapons)
        if (carried.weapon.type().kind == WeaponKind::kShield)
            return &carried.weapon;
    return nullptr;
}

float Fighter::zoom() const {
    const Weapon *weapon = vehicle < 0 ? shown() : nullptr;
    return controls.zoom && weapon && body.canFire() ? std::max(1.0f, weapon->type().zoom) : 1;
}

Battle::Battle(ClassBook &book, const CollisionWorld &world, uint32_t seed)
    : _book(book), _world(world), _random(seed) {
    for (size_t team = 0; team < kTeams; ++team) {
        _relations[team].fill(Relation::kEnemy);
        _relations[team][team] = Relation::kFriend;
    }
}

int Battle::spawn(const std::string &type, size_t file, int team, const gfx::Vec3 &place, float yaw) {
    const SoldierClass *known = _book.soldier(type, file);
    if (!known)
        return -1;
    auto made = std::make_unique<Fighter>(Fighter{.id = _next++,
                                                  .team = team,
                                                  .player = false,
                                                  .body = Soldier(*known, place, yaw),
                                                  .weapons = {},
                                                  .controls = {},
                                                  .aimFrom = {}});
    for (const WeaponSlot &slot : known->weapons) {
        const WeaponClass *weapon = _book.weapon(slot.weapon, known->file);
        if (!weapon)
            continue;
        const int channel = weapon->kind == WeaponKind::kShield ? 1 : std::clamp(slot.channel, 0, 1);
        int &held = made->held[size_t(channel)];
        if (held < 0)
            held = int(made->weapons.size());
        made->weapons.push_back({Weapon(*weapon, slot.clips), channel});
    }
    _fighters.push_back(std::move(made));
    return _fighters.back()->id;
}

void Battle::setRelation(int team, int other, Relation relation) {
    if (size_t(std::max(team, other)) < kTeams && std::min(team, other) >= 0)
        _relations[size_t(team)][size_t(other)] = relation;
}

Relation Battle::relation(int team, int other) const {
    // Team 0 is nobody.
    if (size_t(std::max(team, other)) >= kTeams || std::min(team, other) <= 0)
        return Relation::kNeutral;
    return _relations[size_t(team)][size_t(other)];
}

void Battle::remove(int fighter) {
    for (const auto &vehicle : _vehicles)
        for (Seat &seat : vehicle->seats())
            if (seat.rider == fighter)
                seat.rider = -1;
    std::erase_if(_fighters, [fighter](const auto &each) { return each->id == fighter; });
}

Fighter *Battle::fighter(int id) {
    return const_cast<Fighter *>(std::as_const(*this).fighter(id));
}

const Fighter *Battle::fighter(int id) const {
    for (const auto &each : _fighters)
        if (each->id == id)
            return each.get();
    return nullptr;
}

std::vector<BattleEvent> Battle::takeEvents() {
    return std::exchange(_events, {});
}

BattleEvent &Battle::tell(BattleEvent::Kind kind, const gfx::Vec3 &place) {
    _events.push_back({.kind = kind, .place = place});
    return _events.back();
}

void Battle::update(float seconds) {
    constexpr float kLongest = 1.0f / 30;
    for (float left = seconds; left > 1e-6f; left -= kLongest) {
        const float part = std::min(left, kLongest);
        for (const auto &each : _fighters)
            updateFighter(*each, part);
        for (const auto &each : _vehicles)
            updateVehicle(*each, part);
        std::erase_if(_vehicles, [](const auto &each) {
            return !each->alive() && !each->isDying() && !each->type().isBuilding() && each->deadTime() > kForgotten;
        });
        // What goes off can set others off, and throw more.
        for (size_t i = 0; i < _shots.size(); ++i)
            if (!_shots[i].gone)
                updateShot(_shots[i], part);
        std::erase_if(_shots, [](const Shot &shot) { return shot.gone; });
    }
}

void Battle::changeWeapons(Fighter &fighter) const {
    const auto change = [&](size_t channel, int &by) {
        int &held = fighter.held[channel];
        const int count = int(fighter.weapons.size());
        if (held < 0 || std::exchange(by, 0) == 0)
            return;
        for (int i = 1; i <= count; ++i) {
            const int next = (held + i) % count;
            if (fighter.weapons[size_t(next)].channel == int(channel)) {
                held = next;
                return;
            }
        }
    };
    change(0, fighter.controls.change);
    change(1, fighter.controls.changeOther);
}

void Battle::updateFighter(Fighter &fighter, float seconds) {
    useSeat(fighter);
    const bool wasAlive = fighter.body.alive();
    if (fighter.vehicle >= 0) {
        if (!wasAlive)
            return;
        fighter.body.update(seconds, fighter.controls, _world);
        fighter.body.takeEvents();
        lockOn(fighter, seconds);
        updateRider(fighter, seconds);
        return;
    }
    changeWeapons(fighter);
    fighter.body.update(seconds, fighter.controls, Surroundings(*this, -1), fighter.zoom());
    fighter.controls.turn = 0; // these are moves, not places
    fighter.controls.look = 0;
    for (const SoldierEvent event : fighter.body.takeEvents()) {
        BattleEvent &told = tell(BattleEvent::Kind::kSoldier, fighter.body.place());
        told.fighter = fighter.id;
        told.soldier = event;
    }
    if (wasAlive && !fighter.body.alive())
        tell(BattleEvent::Kind::kDeath, middleOfBody(fighter.body)).fighter = fighter.id;
    if (!fighter.body.alive())
        return;
    lockOn(fighter, seconds);

    const gfx::Vec3 &velocity = fighter.body.velocity();
    const bool moving = maths::hypot(velocity[0], velocity[2]) > 0.3f;
    for (size_t i = 0; i < fighter.weapons.size(); ++i) {
        Fighter::Carried &carried = fighter.weapons[i];
        Weapon &weapon = carried.weapon;
        const bool main = carried.channel == 0;
        const bool held = fighter.held[size_t(carried.channel)] == int(i);
        const Weapon::Hold hold{.pressed = held && (main ? fighter.controls.fire : fighter.controls.fireOther),
                                .reload = held && main && fighter.controls.reload,
                                .ready = held && fighter.body.canFire(),
                                .moving = moving,
                                .posture = fighter.body.posture()};
        for (const Release &what : weapon.update(seconds, hold)) {
            const gfx::Vec3 place = muzzleOf(fighter);
            release({fighter, place, unit(minus(aimedAt(fighter), place), fighter.body.aim()), velocity}, weapon, what);
        }
        tellWeapon(fighter, weapon, muzzleOf(fighter));
    }
}

void Battle::tellWeapon(const Fighter &fighter, Weapon &weapon, const gfx::Vec3 &place) {
    for (const WeaponEvent event : weapon.takeEvents()) {
        BattleEvent &told = tell(BattleEvent::Kind::kWeapon, place);
        told.fighter = fighter.id;
        told.vehicle = fighter.vehicle;
        told.weapon = &weapon.type();
        told.weaponEvent = event;
    }
}

// (0x4ea770)
void Battle::lockOn(Fighter &fighter, float seconds) const {
    const Weapon *weapon = heldBy(fighter);
    const bool locks = weapon && weapon->type().kind == WeaponKind::kLauncher && weapon->type().lockRange > 0;
    int best = -1;
    if (locks) {
        const gfx::Vec3 from = eyeOf(fighter);
        const gfx::Vec3 way = fighter.body.aim();
        const float narrowest = maths::cos(std::max(weapon->type().lockAngle, 0.02f));
        float nearest = weapon->type().lockRange;
        const auto consider = [&](int id, int team, HealthType type) {
            const std::optional<gfx::Vec3> at = middleOf(id);
            if (!at || !areEnemies(team, fighter.team) || !weapon->type().forTypes[size_t(type)])
                return;
            const gfx::Vec3 to = minus(*at, from);
            const float far = length(to);
            if (far >= nearest || far <= 0 || dot(to, way) < narrowest * far || !canReach(from, id, fighter.vehicle))
                return;
            nearest = far;
            best = id;
        };
        for (const auto &each : _fighters)
            if (each->vehicle < 0)
                consider(each->id, each->team, each->body.type().healthType);
        for (const auto &each : _vehicles)
            consider(each->id(), each->team, each->type().healthType);
    }
    fighter.targetTime = best >= 0 && best == fighter.target ? fighter.targetTime + seconds : 0;
    fighter.target = best;
}

// Up the body and ahead of it, about where the animations hold a rifle's end.
gfx::Vec3 Battle::muzzleOf(const Fighter &fighter) const {
    if (const Seat *seat = seatOf(fighter)) {
        const Vehicle &in = *vehicleOf(fighter);
        if (seat->held[0] < 0)
            return in.eyeOf(*seat);
        const gfx::Vec3 at = along(in.eyeOf(*seat), axisOf(in.viewOf(*seat), 2), kAimReach);
        return in.muzzleOf(*seat, seat->guns[size_t(seat->held[0])], at).place;
    }
    static constexpr gfx::Vec3 kPlaces[kPostures] = {{-0.15f, 1.4f, 0.8f}, {-0.15f, 0.95f, 0.8f}, {-0.1f, 0.35f, 1.3f}};
    const Soldier &body = fighter.body;
    const gfx::Vec3 &place = kPlaces[size_t(body.posture())];
    const gfx::Vec3 low = gfx::transformPoint(body.frame(), {place[0], place[1], 0});
    const gfx::Vec3 out = along(low, body.aim(), place[2]);
    // A wall can be nearer than the end of the weapon.
    if (const std::optional<RayHit> wall = _world.ray(low, out, Stops::kShots))
        return along(low, body.aim(), place[2] * wall->fraction * 0.9f);
    return out;
}

// (0x485430)
gfx::Vec3 Battle::aimedAt(const Fighter &fighter) const {
    const gfx::Vec3 way = fighter.body.aim();
    const gfx::Vec3 from = fighter.aimFrom.value_or(eyeOf(fighter));
    const gfx::Vec3 to = along(from, way, kAimReach);
    const std::optional<Met> met = meet(from, to, fighter.id, fighter.vehicle, false);
    if (!met)
        return to;
    // What's between the camera and the soldier isn't what they aim at.
    const gfx::Vec3 at = along(from, way, met->fraction * kAimReach);
    const gfx::Vec3 ahead = minus(at, muzzleOf(fighter));
    return dot(ahead, way) > 0.5f ? at : to;
}

// Where a way from outside a dome goes into it, as a part of it; 1 if it doesn't.
float entersDome(const Vehicle &under, const gfx::Vec3 &from, const gfx::Vec3 &to) {
    const auto scaled = [&](const gfx::Vec3 &at) {
        const gfx::Vec3 off = minus(at, under.place());
        const float across = under.dome->shieldRadius;
        return gfx::Vec3{off[0] / across, off[1] / under.dome->shieldHeight, off[2] / across};
    };
    const gfx::Vec3 start = scaled(from);
    const gfx::Vec3 way = minus(scaled(to), start);
    const float a = dot(way, way);
    const float b = dot(start, way);
    const float c = dot(start, start) - 1;
    const float inside = b * b - a * c;
    if (c <= 0 || b >= 0 || inside < 0 || a <= 0)
        return 1;
    return std::min(1.0f, (-b - std::sqrt(inside)) / a);
}

std::optional<Battle::Met> Battle::meet(const gfx::Vec3 &from, const gfx::Vec3 &to, int owner, int but,
                                        bool water) const {
    const gfx::Vec3 way = minus(to, from);
    std::optional<Met> best;
    if (const std::optional<RayHit> wall = _world.ray(from, to, Stops::kShots))
        best = Met{.fraction = wall->fraction,
                   .point = wall->point,
                   .normal = wall->normal,
                   .on = wall->object < 0 ? ImpactOn::kTerrain : ImpactOn::kStatic};
    if (water && _water && from[1] > *_water && to[1] <= *_water) {
        const float at = (from[1] - *_water) / (from[1] - to[1]);
        if (!best || at < best->fraction)
            best = Met{.fraction = at, .point = along(from, way, at), .on = ImpactOn::kWater};
    }
    for (const auto &each : _vehicles) {
        if (each->id() == but)
            continue;
        if (const float at = each->alive() && each->dome ? entersDome(*each, from, to) : 1;
            at < 1 && (!best || at < best->fraction)) {
            const gfx::Vec3 point = along(from, way, at);
            best = Met{.fraction = at,
                       .point = point,
                       .normal = unit(minus(point, each->place()), {0, 1, 0}),
                       .on = ImpactOn::kShield};
        }
        const std::optional<RayHit> hit = each->ray(from, to, Stops::kShots);
        if (hit && (!best || hit->fraction < best->fraction))
            best = Met{.fraction = hit->fraction,
                       .point = hit->point,
                       .normal = hit->normal,
                       .vehicle = each.get(),
                       .on = ImpactOn::kRigid};
    }
    for (const auto &each : _fighters) {
        if (each->id == owner || !each->body.alive())
            continue;
        if (const Seat *seat = seatOf(*each); seat && (!seat->type->isExposed || each->vehicle == but))
            continue;
        const auto take = [&](const BodyPart &part, bool shield) {
            const float at = meetsRound(from, way, part.low, part.high, part.radius);
            if (at > 1 || (best && at >= best->fraction))
                return;
            const gfx::Vec3 point = along(from, way, at);
            const gfx::Vec3 normal = unit(minus(point, nearestOn(part, point)), unit(times(way, -1)));
            const bool person = each->body.type().healthType <= HealthType::kAnimal;
            const ImpactOn on = shield ? ImpactOn::kShield : (person ? ImpactOn::kSoft : ImpactOn::kRigid);
            best = Met{.fraction = at,
                       .point = point,
                       .normal = normal,
                       .fighter = each.get(),
                       .shield = shield,
                       .head = part.head,
                       .on = on};
        };
        const Weapon *shield = each->shield();
        if (shield && shield->shieldOn()) {
            const gfx::Vec3 centre = gfx::transformPoint(each->body.frame(), shield->type().shieldOffset);
            take({centre, centre, shield->type().shieldRadius}, true);
            continue;
        }
        for (const BodyPart &part : each->body.body())
            take(part, false);
    }
    return best;
}

// (0x44f5a0)
bool Battle::hurt(Fighter &whom, float amount, const std::array<float, kHealthTypes> &scales, float shieldScale, int by,
                  const gfx::Vec3 &way) {
    if (!whom.body.alive() || amount <= 0)
        return false;
    const Fighter *who = fighter(by);
    // Players aren't hurt by those of their own side whom nobody plays.
    if (who && who->id != whom.id && areFriends(who->team, whom.team) && whom.player && !who->player)
        return false;
    if (who && who->id != whom.id && areFriends(who->team, whom.team)) // (0x44f6b8)
        amount *= _friendlyFire;
    for (Fighter::Carried &carried : whom.weapons)
        if (carried.weapon.shieldOn() && shieldScale > 0)
            amount = carried.weapon.hitShield(amount * shieldScale) / shieldScale;
    const float lost = amount * scales[size_t(whom.body.type().healthType)];
    if (lost <= 0)
        return false;
    const gfx::Mat4 frame = whom.body.frame();
    const float ahead = dot(way, axisOf(frame, 2));
    const float aside = dot(way, axisOf(frame, 0));
    if (std::abs(ahead) >= std::abs(aside))
        whom.body.setFell(ahead < 0 ? 0 : 1);
    else
        whom.body.setFell(aside < 0 ? 2 : 3);
    const bool died = whom.body.hurt(lost);
    if (died && whom.vehicle >= 0)
        leave(whom);
    BattleEvent &told = tell(died ? BattleEvent::Kind::kDeath : BattleEvent::Kind::kHurt, whom.body.place());
    told.place[1] += whom.body.height() * kMiddle;
    told.fighter = whom.id;
    told.by = by;
    told.amount = lost;
    return died;
}

void Battle::shove(Fighter &whom, const gfx::Vec3 &push) {
    // Shields and droidekas' weight keep them where they are.
    if (whom.body.type().kind == SoldierClass::Kind::kDroideka || whom.vehicle >= 0)
        return;
    const float chance = random::unit(_random);
    whom.body.throwAt(push, chance);
}

// (0x4d2e90)
void Battle::explode(const ExplosionClass &type, const gfx::Vec3 &place, const gfx::Vec3 &normal, int by) {
    BattleEvent &told = tell(BattleEvent::Kind::kExplosion, place);
    told.explosion = &type;
    told.normal = normal;
    told.by = by;
    const float reach = std::max(type.damageOuter, type.pushOuter);
    const gfx::Vec3 from = along(place, normal, 0.1f);
    for (const auto &each : _fighters) {
        if (const Seat *seat = seatOf(*each); !each->body.alive() || (seat && !seat->type->isExposed))
            continue;
        float far = reach;
        for (const BodyPart &part : each->body.body())
            far = std::min(far, std::max(0.0f, length(minus(nearestOn(part, place), place)) - part.radius));
        const gfx::Vec3 middle = middleOfBody(each->body);
        if (far >= reach || ray(from, middle, Stops::kShots))
            continue;
        const gfx::Vec3 way = unit(minus(middle, place));
        hurt(*each, type.damage * falloff(far, type.damageInner, type.damageOuter), type.scales, 1, by, way);
        if (const float push = type.push * falloff(far, type.pushInner, type.pushOuter); push > 0)
            shove(*each, times(way, push));
    }
    for (const auto &each : _vehicles) {
        const gfx::Vec3 to = minus(each->middle(), place);
        if (!each->alive() || length(to) > reach + each->type().radius + each->type().height)
            continue;
        // How far off its nearest side is.
        float far = reach;
        for (const Contact &contact : each->ball(place, reach, Stops::kShots))
            far = std::min(far, std::max(0.0f, reach - contact.depth));
        if (far >= reach)
            continue;
        if (const float push = type.push * falloff(far, type.pushInner, type.pushOuter); push > 0)
            each->push(times(unit(to), push * kVehicleShove));
        hurtVehicle(*each, type.damage * falloff(far, type.damageInner, type.damageOuter), type.scales, by);
    }
    // Mines beside it are hurt too.
    for (Shot &shot : _shots)
        if (!shot.gone && shot.type->maxHealth > 0)
            shot.health -= type.damage * falloff(length(minus(shot.place, place)), type.damageInner, type.damageOuter);
}

void Battle::release(const Source &source, const Weapon &weapon, const Release &what) {
    Fighter &fighter = source.fighter;
    const WeaponClass &type = *what.type;
    if (type.kind == WeaponKind::kMelee) {
        strike(fighter, type);
        return;
    }
    if (type.kind == WeaponKind::kRepair) {
        repair(fighter, what);
        return;
    }
    const OrdnanceClass *ordnance = _book.ordnance(type.ordnance, type.file);
    if (!ordnance)
        return;
    // One draw a statement, so that every compiler makes them in the same order.
    const float yawOff = random::between(_random, -1.0f, 1.0f) * what.yawSpread;
    const float pitchOff = random::between(_random, -1.0f, 1.0f) * what.pitchSpread;
    const gfx::Vec3 &straight = source.way;
    float yaw = maths::atan2(straight[0], straight[2]) + yawOff;
    float pitch = maths::asin(std::clamp(straight[1], -1.0f, 1.0f)) + pitchOff + type.elevation;
    if (!type.pattern.empty()) {
        const auto &off = type.pattern[size_t(what.barrel) % type.pattern.size()];
        pitch += off[0];
        yaw += off[1];
    }
    const gfx::Vec3 way{maths::sin(yaw) * maths::cos(pitch), maths::sin(pitch), maths::cos(yaw) * maths::cos(pitch)};
    if (ordnance->kind == OrdnanceKind::kArc)
        lightning(source, what, *ordnance, way);
    else if (ordnance->kind != OrdnanceKind::kDroid)
        launch(source, what, *ordnance, way);
    keepWithin(fighter, weapon.type(), *ordnance);
}

void Battle::launch(const Source &source, const Release &what, const OrdnanceClass &type, const gfx::Vec3 &way) {
    const Fighter &fighter = source.fighter;
    const WeaponClass &weapon = *what.type;
    Shot shot;
    shot.id = _nextShot++;
    shot.type = &type;
    shot.weapon = &weapon;
    shot.owner = fighter.id;
    shot.from = fighter.vehicle;
    shot.team = fighter.team;
    shot.place = source.place;
    shot.health = type.maxHealth;
    shot.strength = what.strength;
    switch (weapon.kind) {
    case WeaponKind::kGrenade: {
        const float strength = weapon.strengthLeast + (weapon.strengthMost - weapon.strengthLeast) * what.strength;
        shot.velocity = plus(times(way, type.speed * strength), source.velocity); // (0x4e8f20)
        break;
    }
    case WeaponKind::kDispenser:
        // Put down just ahead.
        shot.velocity = along(source.velocity, fighter.body.aim(), 2);
        shot.up = {0, 1, 0};
        break;
    default:
        shot.velocity = times(way, type.speed);
        if (type.kind == OrdnanceKind::kShell) // a bomb falls on ahead
            shot.velocity = plus(shot.velocity, source.velocity);
        break;
    }
    if (weapon.kind == WeaponKind::kLauncher && fighter.targetTime >= weapon.lockTime)
        shot.target = fighter.target;
    _shots.push_back(shot);
}

// The oldest goes where there are too many.
void Battle::keepWithin(const Fighter &fighter, const WeaponClass &weapon, const OrdnanceClass &type) {
    if (weapon.maxItems <= 0)
        return;
    int count = 0;
    for (auto shot = _shots.rbegin(); shot != _shots.rend(); ++shot)
        if (shot->owner == fighter.id && shot->type == &type && !shot->gone && ++count > weapon.maxItems)
            shot->gone = true;
}

// (0x4eb6b0)
void Battle::strike(Fighter &fighter, const WeaponClass &type) {
    constexpr float kReach = 1.1f;
    constexpr float kRadius = 1;
    constexpr float kDamage = 1000;
    static constexpr std::array<float, kHealthTypes> kScales{1, 1, 1, 1, 1};
    gfx::Vec3 at = along(fighter.body.place(), axisOf(fighter.body.frame(), 2), kReach);
    at[1] += 1.2f;
    for (const auto &each : _fighters) {
        if (each->id == fighter.id || !areEnemies(each->team, fighter.team) || !each->body.alive() ||
            each->vehicle >= 0)
            continue;
        for (const BodyPart &part : each->body.body()) {
            const gfx::Vec3 point = nearestOn(part, at);
            if (length(minus(point, at)) > kRadius + part.radius || ray(fighter.body.eye(), point, Stops::kShots))
                continue;
            BattleEvent &told = tell(BattleEvent::Kind::kStrike, point);
            told.fighter = each->id;
            told.by = fighter.id;
            told.weapon = &type;
            hurt(*each, kDamage, kScales, 1, fighter.id, fighter.body.aim());
            break;
        }
    }
    for (const auto &each : _vehicles) {
        if (!each->alive() || each->ball(at, kRadius, Stops::kShots).empty() || areFriends(each->team, fighter.team))
            continue;
        BattleEvent &told = tell(BattleEvent::Kind::kStrike, at);
        told.vehicle = each->id();
        told.by = fighter.id;
        told.weapon = &type;
        hurtVehicle(*each, kDamage, kScales, fighter.id);
    }
}

// (0x4ec400)
void Battle::repair(const Fighter &fighter, const Release &what) {
    constexpr float kReach = 2.5f;
    const gfx::Vec3 from = fighter.body.eye();
    const std::optional<Met> met = meet(from, along(from, fighter.body.aim(), kReach), fighter.id, -1, false);
    const auto given = [&](HealthType type) { return what.type->repairs[size_t(type)] * what.type->shotDelay; };
    // A trap that's been set off has nothing to aim at but where it's mended.
    for (const auto &each : _vehicles)
        if (each->isSprung() && !each->alive() &&
            length(minus(each->nodeAt(each->type().motion->buildNode), from)) < kReach)
            rebuild(*each, given(each->type().healthType));
    if (!met)
        return;
    if (met->fighter && areFriends(met->fighter->team, fighter.team))
        met->fighter->body.heal(given(met->fighter->body.type().healthType));
    if (met->vehicle && !areEnemies(met->vehicle->team, fighter.team))
        met->vehicle->heal(given(met->vehicle->type().healthType));
    if (met->vehicle && !met->vehicle->alive())
        rebuild(*met->vehicle, given(met->vehicle->type().healthType));
}

// (0x4d8c20)
void Battle::lightning(const Source &source, const Release &what, const OrdnanceClass &type, const gfx::Vec3 &way) {
    const Fighter &fighter = source.fighter;
    gfx::Vec3 from = source.place;
    float damage = type.damage + (std::max(type.maxDamage, type.damage) - type.damage) * what.strength;
    std::vector<int> struck{fighter.id};
    const auto next = [&](bool first) -> Fighter * {
        Fighter *best = nullptr;
        float nearest = first ? type.coneLength : type.jumpDistance;
        for (const auto &each : _fighters) {
            const gfx::Vec3 to = minus(middleOfBody(each->body), from);
            const float far = length(to);
            if (!areEnemies(each->team, fighter.team) || !each->body.alive() || each->vehicle >= 0 || far >= nearest ||
                std::find(struck.begin(), struck.end(), each->id) != struck.end())
                continue;
            if (first) {
                const float ahead = dot(to, way);
                if (ahead <= 0 || length(along(to, way, -ahead)) > type.coneSine * far)
                    continue;
            }
            if (ray(from, middleOfBody(each->body), Stops::kShots))
                continue;
            nearest = far;
            best = each.get();
        }
        return best;
    };
    const auto bolt = [&](const gfx::Vec3 &to) {
        BattleEvent &told = tell(BattleEvent::Kind::kLightning, from);
        told.to = to;
        told.ordnance = &type;
        told.by = fighter.id;
    };
    for (int i = 0; i < type.mostTargets && damage >= type.leastDamage; ++i) {
        Fighter *target = next(i == 0);
        if (!target)
            break;
        const gfx::Vec3 to = middleOfBody(target->body);
        bolt(to);
        struck.push_back(target->id);
        const gfx::Vec3 along = unit(minus(to, from));
        hurt(*target, damage, type.scales, type.shieldScale, fighter.id, along);
        damage -= type.jumpDeduction;
        from = to;
    }
    if (struck.size() == 1) {
        const gfx::Vec3 end = along(from, way, type.coneLength);
        const std::optional<RayHit> wall = _world.ray(from, end, Stops::kShots);
        bolt(wall ? wall->point : end);
    }
}

} // namespace reluva::zero
