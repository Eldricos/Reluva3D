// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What's in the air in a battle, or lying about.

#include "common/maths.h"
#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::zero {

namespace {

constexpr float kShellGravity = 9.8f; // (0x4de6f0)

bool lies(const OrdnanceClass &type) {
    return type.kind == OrdnanceKind::kMine || type.kind == OrdnanceKind::kPowerup;
}

bool falls(const OrdnanceClass &type) {
    return type.kind == OrdnanceKind::kShell || type.kind == OrdnanceKind::kSticky || lies(type);
}

} // namespace

void Battle::updateShot(Shot &shot, float seconds) {
    const OrdnanceClass &type = *shot.type;
    if (type.kind == OrdnanceKind::kCable) {
        updateCable(shot, seconds);
        return;
    }
    // It goes no further than its life lasts.
    const float left = type.life > 0 ? type.life - shot.age : seconds;
    const float part = std::min(seconds, left);
    shot.age += seconds;
    if (shot.stuckTo >= 0) {
        if (const Fighter *held = fighter(shot.stuckTo))
            shot.place = gfx::transformPoint(held->body.frame(), shot.stuckAt);
        else if (const Vehicle *on = vehicle(shot.stuckTo))
            shot.place = gfx::transformPoint(on->frame(), shot.stuckAt);
    } else if (!shot.resting && part > 0) {
        steer(shot, part);
        fly(shot, part);
    }
    if (shot.gone)
        return;
    if (lies(type))
        updateLying(shot, seconds);
    if (!shot.gone && type.life > 0 && shot.age >= type.life)
        expire(shot);
}

// Flies, then holds on to a walker, winds about its legs as whoever shot it
// goes round, and wears it down once it's wound up (0x4e0cd2).
void Battle::updateCable(Shot &shot, float seconds) {
    const OrdnanceClass &type = *shot.type;
    const Vehicle *source = shot.from < 0 ? nullptr : vehicle(shot.from);
    const auto lose = [&] {
        BattleEvent &told = tell(BattleEvent::Kind::kExpire, shot.place);
        told.ordnance = &type;
        told.weapon = shot.weapon;
        shot.gone = true;
    };
    if (shot.from >= 0 && (!source || !source->alive())) {
        lose();
        return;
    }
    if (shot.stuckTo < 0) {
        const gfx::Vec3 to = along(shot.place, shot.velocity, seconds);
        const std::optional<Met> met = meet(shot.place, to, shot.owner, shot.from, true);
        for (const auto &each : _vehicles)
            if (const std::optional<RayHit> hit = each->ray(shot.place, to, Stops::kCables);
                hit && each->id() != shot.from && each->alive() && (!met || hit->fraction <= met->fraction + 0.05f)) {
                shot.stuckTo = each->id();
                shot.place = hit->point;
                shot.coils = {gfx::transformPoint(undone(each->frame()), hit->point)};
                BattleEvent &told = tell(BattleEvent::Kind::kImpact, hit->point);
                told.ordnance = &type;
                told.on = ImpactOn::kRigid;
                told.normal = hit->normal;
                told.vehicle = each->id();
                return;
            }
        shot.place = to;
        if (met || !source || length(minus(to, source->place())) > type.cableReach)
            lose();
        return;
    }
    Vehicle *walker = vehicle(shot.stuckTo);
    if (!walker || !walker->alive()) {
        lose();
        return;
    }
    shot.place = gfx::transformPoint(walker->frame(), shot.coils.back());
    if (source) {
        wind(shot, *walker, source->place());
        if (length(minus(source->place(), shot.place)) > type.cableLength)
            lose();
        return;
    }
    constexpr float kSteps = 30; // a second, each of which hurts it
    hurtVehicle(*walker, type.damage * kSteps * seconds, type.scales, shot.owner);
}

// Where the cable crosses another leg than the last it holds on there too.
void Battle::wind(Shot &cable, Vehicle &walker, const gfx::Vec3 &tail) {
    constexpr size_t kWound = 13; // (0x4e1153)
    constexpr float kLeg = 2.5f;  // metres, that are still the same one
    const std::optional<RayHit> hit = walker.ray(tail, cable.place, Stops::kCables);
    if (!hit)
        return;
    const gfx::Vec3 off = minus(hit->point, cable.place);
    if (maths::hypot(off[0], off[2]) < kLeg)
        return;
    cable.place = along(hit->point, hit->normal, 0.1f);
    cable.coils.push_back(gfx::transformPoint(undone(walker.frame()), cable.place));
    if (cable.coils.size() >= kWound)
        cable.from = -1;
}

// (0x47d440, 0x4f9d20)
void Battle::updateLying(Shot &shot, float seconds) {
    const OrdnanceClass &type = *shot.type;
    if (type.maxHealth > 0 && shot.health <= 0) {
        end(shot, type.deathExplosion, shot.up);
        return;
    }
    const bool mine = type.kind == OrdnanceKind::kMine;
    constexpr float kTakenAfter = 0.5f;
    if (mine ? !shot.resting || type.life > 0 : shot.age - seconds < kTakenAfter)
        return;
    constexpr float kReach = 1;
    const float reach = mine ? type.triggerRadius : kReach;
    for (const auto &each : _vehicles) {
        // Vehicles set mines off, but don't take what's dropped.
        if (!mine || each->type().isBuilding() || !each->alive() || areFriends(each->team, shot.team) ||
            each->team == 0 || each->ball(shot.place, reach, Stops::kVehicles).empty())
            continue;
        end(shot, type.triggerExplosion, shot.up);
        return;
    }
    for (const auto &each : _fighters) {
        if (!each->body.alive() || each->vehicle >= 0 || (mine && areFriends(each->team, shot.team)))
            continue;
        const gfx::Vec3 to = minus(each->body.place(), shot.place);
        if (maths::hypot(to[0], to[2]) > reach || std::abs(to[1]) > each->body.height())
            continue;
        if (mine) {
            end(shot, type.triggerExplosion, shot.up);
            return;
        }
        const bool hurt = each->body.health() < each->body.type().maxHealth && type.giveHealth > 0;
        bool took = hurt;
        if (hurt)
            each->body.heal(type.giveHealth);
        for (Fighter::Carried &carried : each->weapons)
            took = carried.weapon.addClips(type.giveAmmo) || took;
        if (!took)
            continue;
        BattleEvent &told = tell(BattleEvent::Kind::kPickup, shot.place);
        told.fighter = each->id;
        told.ordnance = &type;
        shot.gone = true;
        return;
    }
}

// (0x4dd300)
void Battle::steer(Shot &shot, float seconds) const {
    const OrdnanceClass &type = *shot.type;
    if (falls(type)) {
        const bool under = _water && shot.place[1] < *_water;
        constexpr float kDrag = 0.7f; // in water
        constexpr float kSink = 0.5f;
        if (under)
            shot.velocity = {shot.velocity[0] * kDrag, -kSink, shot.velocity[2] * kDrag};
        else
            shot.velocity[1] -= kShellGravity * type.gravity * seconds;
        return;
    }
    if (type.kind != OrdnanceKind::kMissile)
        return;
    const float speed = length(shot.velocity);
    gfx::Vec3 way = unit(shot.velocity);
    if (type.waverTurn > 0 && type.waverRate > 0) {
        // Round and round, a little off its way.
        const float round = 2 * std::numbers::pi_v<float> * type.waverRate * shot.age + float(shot.id % 8);
        const gfx::Vec3 side = unit(cross(way, {0, 1, 0}), {1, 0, 0});
        const gfx::Vec3 up = cross(side, way);
        way = unit(along(along(way, side, maths::cos(round) * type.waverTurn * seconds * 0.2f), up,
                         maths::sin(round) * type.waverTurn * seconds * 0.2f));
    }
    const std::optional<gfx::Vec3> at = shot.target >= 0 ? middleOf(shot.target) : std::nullopt;
    if (at && type.turnRate > 0) {
        const gfx::Vec3 wanted = unit(minus(*at, shot.place));
        const float angle = maths::acos(std::clamp(dot(way, wanted), -1.0f, 1.0f));
        const float turn = type.turnRate * seconds;
        way = angle <= turn ? wanted : unit(along(times(way, 1 - turn / angle), wanted, turn / angle));
    }
    shot.velocity = times(way, speed);
}

// (0x4d5190)
void Battle::fly(Shot &shot, float seconds) {
    const OrdnanceClass &type = *shot.type;
    const gfx::Vec3 to = along(shot.place, shot.velocity, seconds);
    // What it's thrown by doesn't stop it.
    const std::optional<Met> met = meet(shot.place, to, shot.owner, shot.from, true);
    if (!lies(type) && type.damage > 0)
        hitLying(shot.place, met ? met->point : to, type.damage);
    if (!met) {
        shot.place = to;
        return;
    }
    if (met->on == ImpactOn::kWater && falls(type)) {
        BattleEvent &told = tell(BattleEvent::Kind::kImpact, met->point);
        told.ordnance = &type;
        told.on = met->on;
        shot.place = met->point;
        return;
    }
    if (falls(type) && type.impactExplosion.empty())
        bounce(shot, *met);
    else
        hit(shot, *met);
}

// Mines can be shot.
void Battle::hitLying(const gfx::Vec3 &from, const gfx::Vec3 &to, float amount) {
    constexpr float kRadius = 0.25f;
    const gfx::Vec3 way = minus(to, from);
    const float size = dot(way, way);
    for (Shot &shot : _shots) {
        if (shot.gone || !shot.resting || shot.type->maxHealth <= 0 || size <= 0)
            continue;
        const float at = std::clamp(dot(minus(shot.place, from), way) / size, 0.0f, 1.0f);
        if (length(minus(along(from, way, at), shot.place)) < kRadius)
            shot.health -= amount;
    }
}

// (0x4db2d0, 0x4de940, 0x47a870)
void Battle::bounce(Shot &shot, const Met &met) {
    const OrdnanceClass &type = *shot.type;
    const bool sticks = met.fighter   ? type.sticksTo[size_t(met.fighter->body.type().healthType)]
                        : met.vehicle ? type.sticksTo[size_t(met.vehicle->type().healthType)]
                                      : (met.on == ImpactOn::kTerrain ? type.sticksToGround : type.sticksTo[4]);
    shot.place = along(met.point, met.normal, 0.02f);
    if (met.fighter && type.damage > 0) { // a stone or a spear
        const gfx::Vec3 way = unit(shot.velocity);
        hurt(*met.fighter, type.damage, type.scales, type.shieldScale, shot.owner, way);
    }
    if (sticks) {
        shot.resting = true;
        shot.velocity = {};
        shot.up = met.normal;
        if (met.fighter) {
            shot.stuckTo = met.fighter->id;
            shot.stuckAt = gfx::transformPoint(undone(met.fighter->body.frame()), shot.place);
        } else if (met.vehicle) {
            shot.stuckTo = met.vehicle->id();
            shot.stuckAt = gfx::transformPoint(undone(met.vehicle->frame()), shot.place);
        }
        return;
    }
    const float into = -dot(shot.velocity, met.normal);
    const gfx::Vec3 skid = along(shot.velocity, met.normal, into);
    const float speed = length(skid);
    // The harder it hits, the more of its slide it loses.
    const float slowed = std::max(0.0f, speed - into * type.friction * (type.rebound + 1));
    shot.velocity = along(speed > 0 ? times(skid, slowed / speed) : gfx::Vec3{}, met.normal, into * type.rebound);
    constexpr int kSlowBounces = 4; // before it lies still
    const bool slow = dot(shot.velocity, shot.velocity) < 1;
    if (slow)
        ++shot.bounces;
    BattleEvent &told = tell(BattleEvent::Kind::kBounce, shot.place);
    told.ordnance = &type;
    told.amount = into;
    const bool still = shot.bounces >= kSlowBounces || (lies(type) && into <= 1);
    if (met.normal[1] > 0.6f && !met.fighter && still) {
        shot.resting = true;
        shot.velocity = {};
        shot.up = met.normal;
    }
}

void Battle::hit(Shot &shot, const Met &met) {
    const OrdnanceClass &type = *shot.type;
    shot.place = met.point;
    BattleEvent &told = tell(BattleEvent::Kind::kImpact, met.point);
    told.ordnance = &type;
    told.on = met.on;
    told.normal = met.normal;
    told.by = shot.owner;
    if (met.vehicle) {
        told.vehicle = met.vehicle->id();
        hurtVehicle(*met.vehicle, type.damage, type.scales, shot.owner);
    }
    if (met.fighter) {
        told.fighter = met.fighter->id;
        told.head = met.head;
        const gfx::Vec3 way = unit(shot.velocity);
        hurt(*met.fighter, type.damage, type.scales, type.shieldScale, shot.owner, way);
        if (type.push > 0 && !met.shield)
            shove(*met.fighter, times(way, type.push));
    }
    end(shot, type.impactExplosion, met.normal);
}

void Battle::end(Shot &shot, const std::string &explosion, const gfx::Vec3 &normal) {
    shot.gone = true;
    // Exploding can move the shots, and this one with them.
    const gfx::Vec3 place = shot.place;
    const int owner = shot.owner;
    if (const ExplosionClass *type = _book.explosion(explosion, shot.type->file))
        explode(*type, place, normal, owner);
}

void Battle::expire(Shot &shot) {
    const OrdnanceClass &type = *shot.type;
    BattleEvent &told = tell(BattleEvent::Kind::kExpire, shot.place);
    told.ordnance = &type;
    told.normal = shot.up;
    end(shot, type.expireExplosion, shot.up);
}

} // namespace reluva::zero
