// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How the computer's soldiers use vehicles and fixed guns
// (docs/engines/zero/games/swbf/systems/computer-soldiers.md).

#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/computer_soldiers.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kLongestFlight = 90;   // seconds before they come down to take a post
constexpr float kWalkFromLanding = 60; // metres
constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kFurthestRide = 45; // metres, that they walk to one (0x4ab7e0)
constexpr float kLongestWalk = 25;  // seconds, before they give it up
constexpr float kLeftAlone = 20;    // seconds they sit at a gun with nobody about
constexpr float kNoRideAfter = 15;  // seconds before they take another

float acrossTo(float yaw, const gfx::Vec3 &way) {
    return std::remainder(maths::atan2(way[0], way[2]) - yaw, 2 * kPi);
}

float level(const gfx::Vec3 &way) {
    return maths::hypot(way[0], way[2]);
}

} // namespace

// Pressed every other time, so that each is a press of its own.
void ComputerSoldiers::tap(bool &control, Mind &mind) {
    mind.tapped = !mind.tapped;
    control = mind.tapped;
}

// The nearest with a seat nobody else is on their way to.
bool ComputerSoldiers::chooseRide(const Fighter &fighter, Mind &mind) {
    mind.ride = -1;
    if (mind.noRide > 0 || fighter.body.type().kind == SoldierClass::Kind::kDroideka)
        return false;
    const uint32_t chance = random::below(_random, 4);
    int best = -1;
    float nearest = _conquest.setup().vehicleReach;
    for (const auto &each : _battle.vehicles()) {
        const float far = length(minus(each->place(), fighter.body.place()));
        if (far >= nearest || !_battle.mayEnter(fighter, *each))
            continue;
        const int free = int(
            std::count_if(each->seats().begin(), each->seats().end(), [](const Seat &seat) { return seat.rider < 0; }));
        const int coming = int(std::count_if(_minds.begin(), _minds.end(), [&](const auto &other) {
            return other.second.ride == each->id() && _battle.fighter(other.first)->vehicle < 0;
        }));
        const bool spared = each->type().keepsForPlayer &&
                            std::any_of(_battle.fighters().begin(), _battle.fighters().end(), [&](const auto &other) {
                                return other->player && other->team == fighter.team;
                            });
        // Guns only now and then: somebody has to take the posts.
        if (free - coming <= (spared ? 1 : 0) || (each->type().isBuilding() && chance != 0))
            continue;
        nearest = far;
        best = each->id();
    }
    mind.ride = best;
    mind.rideFor = 0;
    if (best >= 0)
        mind.navigator.setGoal(_battle.vehicle(best)->place());
    return best >= 0;
}

bool ComputerSoldiers::goToRide(Fighter &fighter, Mind &mind, float seconds) {
    if (mind.ride < 0)
        return false;
    const Vehicle *there = std::as_const(_battle).vehicle(mind.ride);
    mind.rideFor += seconds;
    if (!there || !_battle.mayEnter(fighter, *there) || mind.rideFor > kLongestWalk || mind.navigator.isLost()) {
        mind.ride = -1;
        mind.post = -1;
        mind.noRide = kNoRideAfter;
        return false;
    }
    if (_battle.vehicleBeside(fighter) == mind.ride) {
        tap(fighter.controls.use, mind);
        return true;
    }
    const Heading heading = mind.navigator.update(seconds, fighter.body.place(), _random);
    // The way may end at its side: straight on from there.
    const gfx::Vec3 to = minus(there->place(), fighter.body.place());
    const gfx::Vec3 way = level(heading.way) > 0.5f ? heading.way : unit({to[0], 0, to[2]}, {0, 0, 1});
    fighter.controls.turn = std::clamp(acrossTo(fighter.body.yaw(), way), -4 * seconds, 4 * seconds);
    walk(fighter, way);
    fighter.controls.jump = heading.jump && fighter.body.onGround();
    return true;
}

void ComputerSoldiers::ride(Fighter &fighter, Mind &mind, float seconds) {
    const Vehicle &in = *_battle.vehicleOf(fighter);
    const Seat &seat = *_battle.seatOf(fighter);
    if (mind.ride != in.id() || !mind.around) {
        mind.ride = in.id();
        mind.rideFor = 0;
        mind.idle = 0;
        mind.around = std::make_unique<Battle::Surroundings>(_battle, in.id());
        mind.navigator = Navigator(_field, *mind.around, {in.type().size, in.type().radius});
        mind.post = -1;
        // Some fly to fight, and some to get somewhere.
        mind.lands = random::below(_random, 2) == 0;
    }
    mind.rideFor += seconds;
    const bool flies = in.type().kind == VehicleClass::Kind::kFlyer;
    mind.lands = mind.lands || (flies && mind.rideFor > kLongestFlight);
    lookAround(fighter, mind, seconds);
    const std::optional<Battle::Target> enemy = _battle.target(mind.enemy);
    mind.idle = enemy ? 0 : mind.idle + seconds;
    const auto getOut = [&] {
        tap(fighter.controls.use, mind);
        mind.noRide = kNoRideAfter;
        if (fighter.controls.use) {
            mind.around.reset();
            mind.navigator = Navigator(_field, _around, {});
            mind.ride = -1;
            mind.post = -1;
        }
    };
    if (in.type().isBuilding()) {
        if (mind.idle > kLeftAlone && !_conquest.setup().staysInGuns) {
            getOut();
            return;
        }
        if (enemy)
            useGuns(fighter, seat, *enemy, mind, seconds);
        return;
    }
    if (fighter.seat != 0) {
        if (in.driver() < 0) // somebody has to
            fighter.controls.changeSeat = 1;
        else if (enemy)
            useGuns(fighter, seat, *enemy, mind, seconds);
        return;
    }
    if (mind.post < 0) {
        chooseGoal(_conquest.characterOf(fighter.id), mind);
        mind.idle = 0;
    }
    const CommandPost *post = mind.post < 0 ? nullptr : &_conquest.posts()[size_t(mind.post)];
    const bool own = post && post->team() != 0 && _battle.areFriends(post->team(), fighter.team);
    const bool isThere = post && post->isNear(in.place());
    const bool stands = !flies || in.flight() == Flight::kLanded;
    // One that landed is seldom on the post itself.
    const bool walksOn =
        flies ? post && level(minus(originOf(post->place()), in.place())) < kWalkFromLanding : isThere && !enemy;
    if (stands && mind.rideFor > 3 && ((walksOn && !own) || mind.navigator.isLost())) {
        getOut(); // only those on foot take posts
        return;
    }
    if (isThere && own)
        mind.post = -1;
    if (flies)
        fly(fighter, in, mind, seconds);
    else
        drive(fighter, in, mind, seconds);
}

void ComputerSoldiers::useGuns(Fighter &fighter, const Seat &seat, const Battle::Target &enemy, Mind &mind,
                               float seconds) {
    if (seat.guns.empty())
        return;
    const gfx::Vec3 eye = _battle.eyeOf(fighter);
    const Weapon *weapon = _battle.heldBy(fighter);
    const float far = length(minus(enemy.middle, eye));
    // Ahead of what moves, by how long a shot takes.
    const OrdnanceClass *shot = weapon ? _battle.ordnanceOf(weapon->type()) : nullptr;
    const float time = shot && shot->speed > 1 ? std::min(far / shot->speed, 1.5f) : 0;
    if (mind.unseen < 0.5f)
        mind.seenAt = along(enemy.middle, enemy.velocity, time);
    aim(fighter, mind.seenAt, mind, seconds);
    const gfx::Vec3 to = minus(mind.seenAt, eye);
    const float off = maths::acos(std::clamp(dot(unit(to), fighter.body.aim()), -1.0f, 1.0f));
    const float near = std::max(maths::atan2(enemy.width, far), 0.04f);
    if (off > near * 1.5f || mind.unseen > 1)
        return;
    mind.trigger = !mind.trigger; // each shot may need a pull of its own
    for (const Gun &gun : seat.guns) {
        const WeaponClass &type = gun.weapon.type();
        const float reach = type.rangeMost > 0 ? type.rangeMost * 1.2f : 150;
        if (!type.forTypes[size_t(enemy.type)] || far > reach)
            continue;
        (gun.type->channel == 0 ? fighter.controls.fire : fighter.controls.fireOther) = mind.trigger || !type.single;
    }
}

// On the ground: along the routes wide enough, stopping to fight.
void ComputerSoldiers::drive(Fighter &fighter, const Vehicle &in, Mind &mind, float seconds) {
    const VehicleClass &type = in.type();
    const Heading heading = mind.navigator.update(seconds, in.place(), _random);
    const std::optional<Battle::Target> enemy = _battle.target(mind.enemy);
    if (enemy && mind.unseen < 1) {
        useGuns(fighter, *_battle.seatOf(fighter), *enemy, mind, seconds);
        const float far = length(minus(enemy->place, in.place()));
        const float across = acrossTo(in.yaw(), minus(enemy->place, in.place()));
        constexpr float kClose = 25;
        if (std::abs(across) < 0.6f)
            fighter.controls.forward = far > 2 * kClose ? 0.6f : (far < kClose ? -0.4f : 0);
        return;
    }
    if (level(heading.way) < 0.5f)
        return;
    const float across = acrossTo(in.yaw(), heading.way);
    const float most = type.kind == VehicleClass::Kind::kWalker ? type.standingTurn : type.turnRate;
    fighter.controls.turn = std::clamp(across * 2, -most, most) * seconds;
    fighter.controls.look = std::clamp(-fighter.body.pitch(), -seconds, seconds);
    fighter.controls.forward = std::clamp(1.4f - std::abs(across) * 1.2f, 0.0f, 1.0f);
    // Fast ones slow down to see where they're going.
    if (type.forwardSpeed > 25)
        fighter.controls.forward *= 0.5f;
}

// In the air: to a post to land there, or at whom they see and round again.
void ComputerSoldiers::fly(Fighter &fighter, const Vehicle &in, Mind &mind, float seconds) {
    const VehicleClass &type = in.type();
    if (in.flight() == Flight::kLanded) {
        tap(fighter.controls.jump, mind);
        return;
    }
    if (in.flight() == Flight::kTakingOff) {
        fighter.controls.forward = 0;
        return;
    }
    const CommandPost *post = mind.post < 0 ? nullptr : &_conquest.posts()[size_t(mind.post)];
    const bool own = post && post->team() != 0 && _battle.areFriends(post->team(), fighter.team);
    const gfx::Vec3 over = post ? originOf(post->place()) : _field.start(5).value_or(StartPlace{}).place;
    const gfx::Vec3 toPost = minus(over, in.place());
    if (in.flight() == Flight::kLanding) {
        constexpr float kTooLong = 10;
        mind.landing += seconds;
        if (mind.landing > type.landingTime + kTooLong) { // something's in the way down
            mind.landing = 0;
            mind.lands = false;
            mind.rideFor = kLongestFlight / 2;
            tap(fighter.controls.jump, mind);
        }
        return;
    }
    mind.landing = 0;
    const float speed = std::max(length(in.velocity()), 5.0f);
    if (mind.lands && post && !own && level(toPost) < speed * type.landingTime * 0.5f + 10) {
        const gfx::Vec3 below = plus(in.place(), {0, -150, 0});
        const auto ground = _battle.ray(in.place(), below, Stops::kVehicles, in.id());
        if (ground && ground->normal[1] > 0.9f) {
            tap(fighter.controls.jump, mind);
            return;
        }
    }

    const std::optional<Battle::Target> enemy = _battle.target(mind.enemy);
    mind.awayFor -= seconds;
    constexpr float kHeight = 45;
    gfx::Vec3 way = plus(toPost, {0, kHeight, 0});
    if (mind.awayFor > 0) {
        way = mind.awayWay;
    } else if (enemy && mind.unseen < 1 && mind.rideFor < kLongestFlight) {
        way = minus(enemy->middle, in.place());
        constexpr float kTooNear = 60;
        if (length(way) < kTooNear) {
            mind.awayFor = random::between(_random, 2.5f, 5.0f);
            const float turn = random::between(_random, 0.0f, 2 * kPi);
            mind.awayWay = {maths::sin(turn) * 100, 30, maths::cos(turn) * 100};
        }
    } else if (!mind.lands && level(toPost) < 80) {
        mind.post = -1; // on to another
    }
    fighter.controls.forward = mind.lands && level(toPost) < 120 ? -0.5f : 0.6f;
    // Up, where the ground is near, below or ahead.
    const gfx::Vec3 ahead = along(in.place(), in.velocity(), 1.5f);
    const bool blocked = _battle.ray(in.place(), ahead, Stops::kVehicles, in.id()).has_value();
    const bool low = _battle.ray(in.place(), plus(in.place(), {0, -15, 0}), Stops::kVehicles, in.id()).has_value();
    const float across = acrossTo(in.yaw(), way);
    float up = maths::atan2(way[1], std::max(level(way), 1.0f));
    if (blocked || low)
        up = 0.9f;
    up = std::clamp(up, -0.7f, 0.9f);
    const auto turning = [&](float angle, float most) { return std::clamp(angle * 2, -most, most) * seconds; };
    fighter.controls.turn = turning(across, type.turnRate);
    fighter.controls.look = turning(up - fighter.body.pitch(), type.pitchRate);
    if (type.midSpeed <= 0 && (blocked || low)) // hovers, so it must back off
        fighter.controls.forward = blocked ? -1.0f : 0.3f;
    if (!enemy || mind.awayFor > 0)
        return;
    const float off = maths::acos(std::clamp(dot(unit(way), fighter.body.aim()), -1.0f, 1.0f));
    if (off < 0.08f) {
        mind.trigger = !mind.trigger;
        for (const Gun &gun : in.seats().front().guns)
            (gun.type->channel == 0 ? fighter.controls.fire : fighter.controls.fireOther) =
                gun.weapon.type().forTypes[size_t(enemy->type)] && mind.trigger;
    }
}

} // namespace reluva::zero
