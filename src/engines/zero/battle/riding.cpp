// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The part of a battle that's about vehicles and fixed guns
// (docs/engines/zero/games/swbf/systems/vehicles.md).

#include "common/maths.h"
#include "engines/zero/battle/battle.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kReach = 2; // to get in, from the vehicle's sides
constexpr std::array<float, kHealthTypes> kPlainScales{1, 1, 1, 1, 1};
constexpr float kLethal = 1e6f;
constexpr float kLastsLonger = 1e5f; // what a map puts down

} // namespace

std::vector<Contact> Battle::Surroundings::ball(const gfx::Vec3 &centre, float radius, Stops what) const {
    std::vector<Contact> out = _battle._world.ball(centre, radius, what);
    for (const auto &each : _battle._vehicles)
        if (each->id() != _but)
            for (const Contact &contact : each->ball(centre, radius, what))
                out.push_back(contact);
    return out;
}

int Battle::addVehicle(const std::string &type, size_t file, int team, const gfx::Mat4 &place) {
    const VehicleClass *known = _book.vehicle(type, file);
    if (!known)
        return -1;
    auto made = std::make_unique<Vehicle>(_next++, *known, _book, place);
    made->team = team;
    _vehicles.push_back(std::move(made));
    return _vehicles.back()->id();
}

void Battle::removeVehicle(int id) {
    if (Vehicle *gone = vehicle(id))
        for (const Seat &seat : gone->seats())
            if (Fighter *rider = seat.rider < 0 ? nullptr : fighter(seat.rider))
                leave(*rider);
    std::erase_if(_vehicles, [id](const auto &each) { return each->id() == id; });
}

Vehicle *Battle::vehicle(int id) {
    return const_cast<Vehicle *>(std::as_const(*this).vehicle(id));
}

const Vehicle *Battle::vehicle(int id) const {
    for (const auto &each : _vehicles)
        if (each->id() == id)
            return each.get();
    return nullptr;
}

const Vehicle *Battle::vehicleOf(const Fighter &fighter) const {
    return fighter.vehicle < 0 ? nullptr : vehicle(fighter.vehicle);
}

const Seat *Battle::seatOf(const Fighter &fighter) const {
    const Vehicle *in = vehicleOf(fighter);
    return in && size_t(fighter.seat) < in->seats().size() ? &in->seats()[size_t(fighter.seat)] : nullptr;
}

const Weapon *Battle::heldBy(const Fighter &fighter) const {
    if (const Seat *seat = seatOf(fighter))
        return seat->held[0] < 0 ? nullptr : &seat->guns[size_t(seat->held[0])].weapon;
    return fighter.shown();
}

gfx::Vec3 Battle::eyeOf(const Fighter &fighter) const {
    const Seat *seat = seatOf(fighter);
    return seat ? vehicleOf(fighter)->eyeOf(*seat) : fighter.body.eye();
}

std::optional<RayHit> Battle::ray(const gfx::Vec3 &from, const gfx::Vec3 &to, Stops what, int but) const {
    std::optional<RayHit> best = _world.ray(from, to, what);
    for (const auto &each : _vehicles) {
        if (each->id() == but)
            continue;
        const std::optional<RayHit> hit = each->ray(from, to, what);
        if (hit && (!best || hit->fraction < best->fraction))
            best = hit;
    }
    return best;
}

std::optional<gfx::Vec3> Battle::middleOf(int target) const {
    if (const Fighter *whom = fighter(target)) {
        if (!whom->body.alive())
            return std::nullopt;
        return plus(whom->body.place(), {0, whom->body.height() * 0.55f, 0});
    }
    const Vehicle *what = vehicle(target);
    return what && what->alive() ? std::optional(what->middle()) : std::nullopt;
}

std::optional<Battle::Target> Battle::target(int id) const {
    const std::optional<gfx::Vec3> middle = middleOf(id);
    if (!middle)
        return std::nullopt;
    if (const Fighter *whom = fighter(id)) {
        const Seat *seat = seatOf(*whom);
        if (seat && !seat->type->isExposed)
            return std::nullopt;
        return Target{.id = id,
                      .team = whom->team,
                      .place = whom->body.place(),
                      .middle = *middle,
                      .velocity = whom->body.velocity(),
                      .type = whom->body.type().healthType};
    }
    const Vehicle &what = *vehicle(id);
    return Target{.id = id,
                  .team = what.team,
                  .place = what.place(),
                  .middle = *middle,
                  .velocity = what.velocity(),
                  .type = what.type().healthType,
                  .width = std::min(what.type().radius * 0.5f, what.type().height * 0.5f),
                  .vehicle = true};
}

bool Battle::canReach(const gfx::Vec3 &from, int target, int but) const {
    const std::optional<gfx::Vec3> at = middleOf(target);
    if (!at || _world.ray(from, *at, Stops::kShots))
        return false;
    // Neither it nor what they ride in is in the way of itself.
    const Fighter *whom = fighter(target);
    const int in = whom ? whom->vehicle : target;
    return std::none_of(_vehicles.begin(), _vehicles.end(), [&](const auto &each) {
        return each->id() != but && each->id() != in && each->ray(from, *at, Stops::kShots);
    });
}

bool Battle::mayEnter(const Fighter &fighter, const Vehicle &what) const {
    if (!what.alive() || what.freeSeat() < 0 || !fighter.body.alive() ||
        fighter.body.type().kind == SoldierClass::Kind::kDroideka)
        return false;
    return what.team == 0 || areFriends(what.team, fighter.team) || (what.type().anySide && what.isEmpty());
}

int Battle::vehicleBeside(const Fighter &fighter) const {
    const gfx::Vec3 from = plus(fighter.body.place(), {0, 1, 0});
    int best = -1;
    float nearest = 0;
    for (const auto &each : _vehicles) {
        // By its nearest side, or its seat for one that's tall.
        const float far = length(minus(each->place(), from)) - each->type().radius;
        if (far > kReach || (best >= 0 && far >= nearest) || !mayEnter(fighter, *each))
            continue;
        const float seat = length(minus(originOf(each->seatFrame(each->seats().front())), from));
        if (seat > kReach + 1 && each->ball(from, kReach, Stops::kAll).empty())
            continue;
        best = each->id();
        nearest = far;
    }
    return best;
}

bool Battle::enter(Fighter &fighter, int id) {
    Vehicle *what = vehicle(id);
    if (!what || fighter.vehicle >= 0 || !mayEnter(fighter, *what))
        return false;
    const int seat = what->freeSeat();
    what->seats()[size_t(seat)].rider = fighter.id;
    what->team = fighter.team;
    fighter.vehicle = id;
    fighter.seat = seat;
    const Seat &in = what->seats()[size_t(seat)];
    fighter.body.ride(what->seatFrame(in), axisOf(what->viewOf(in), 2), what->velocity());
    BattleEvent &told = tell(BattleEvent::Kind::kEnter, what->place());
    told.fighter = fighter.id;
    told.vehicle = id;
    return true;
}

void Battle::leave(Fighter &fighter) {
    const int id = std::exchange(fighter.vehicle, -1);
    Vehicle *what = vehicle(id);
    if (!what)
        return;
    const Seat &seat = what->seats()[size_t(fighter.seat)];
    // Beside it, wherever there's room: the left first, then round it.
    const gfx::Vec3 middle = originOf(what->seatFrame(seat));
    const gfx::Vec3 base = seat.type->pilotNode.empty() ? what->place() : middle;
    gfx::Vec3 at = plus(middle, {0, what->type().height, 0});
    constexpr int kWays = 8;
    bool found = false;
    for (const float out : {1.5f, what->type().radius * 0.6f + 1, what->type().radius + 1})
        for (int i = 0; i < kWays && !found; ++i) {
            const float turn = what->yaw() + 1.5707963f + float(i % 2 == 0 ? i / 2 : -(i + 1) / 2) * 0.7853982f;
            const gfx::Vec3 beside = plus(base, {maths::sin(turn) * out, 1, maths::cos(turn) * out});
            const Surroundings around(*this, -1);
            if (_world.ray(plus(base, {0, 1, 0}), beside, Stops::kSoldiers) ||
                !around.ball(beside, 0.5f, Stops::kSoldiers).empty())
                continue;
            const std::optional<RayHit> ground = around.ray(beside, plus(beside, {0, -3, 0}), Stops::kSoldiers);
            at = ground ? ground->point : beside;
            found = true;
        }
    what->seats()[size_t(fighter.seat)].rider = -1;
    if (what->isEmpty() && (what->type().anySide || what->type().isBuilding()))
        what->team = 0; // (0x4b2370)
    fighter.body.alight(at, what->velocity());
    fighter.aimFrom.reset();
    BattleEvent &told = tell(BattleEvent::Kind::kLeave, what->place());
    told.fighter = fighter.id;
    told.vehicle = id;
}

// Getting in and out, and from seat to seat.
void Battle::useSeat(Fighter &fighter) {
    const bool used = fighter.controls.use && !fighter.useWas;
    fighter.useWas = fighter.controls.use;
    const bool changes = std::exchange(fighter.controls.changeSeat, 0) != 0;
    if (!fighter.body.alive())
        return;
    if (fighter.vehicle < 0) {
        if (used)
            enter(fighter, vehicleBeside(fighter));
        return;
    }
    Vehicle *in = vehicle(fighter.vehicle);
    if (!in || used) {
        leave(fighter);
        return;
    }
    const int count = int(in->seats().size());
    for (int i = 1; changes && i < count; ++i) {
        const int next = (fighter.seat + i) % count;
        if (in->seats()[size_t(next)].rider >= 0)
            continue;
        in->seats()[size_t(fighter.seat)].rider = -1;
        in->seats()[size_t(next)].rider = fighter.id;
        fighter.seat = next;
        BattleEvent &told = tell(BattleEvent::Kind::kEnter, in->place());
        told.fighter = fighter.id;
        told.vehicle = in->id();
        break;
    }
}

// A seat's guns are its rider's to use.
void Battle::updateRider(Fighter &fighter, float seconds) {
    Vehicle &in = *vehicle(fighter.vehicle);
    Seat &seat = in.seats()[size_t(fighter.seat)];
    for (size_t channel = 0; channel < 2; ++channel) {
        int &by = channel == 0 ? fighter.controls.change : fighter.controls.changeOther;
        const int count = int(seat.guns.size());
        for (int i = 1; std::exchange(by, 0) != 0 && i <= count; ++i)
            if (const int next = (seat.held[channel] + i) % count;
                seat.guns[size_t(next)].type->channel == int(channel)) {
                seat.held[channel] = next;
                break;
            }
    }
    const bool tows = hasCable(in.id());
    const gfx::Vec3 at = aimedAt(fighter);
    in.aim(seat, seconds, fighter.controls, at);
    for (size_t i = 0; i < seat.guns.size(); ++i) {
        Gun &gun = seat.guns[i];
        const size_t channel = size_t(gun.type->channel);
        const bool held = seat.held[channel] == int(i);
        const bool pressed = channel == 0 ? fighter.controls.fire : fighter.controls.fireOther;
        const Weapon::Hold hold{.pressed = held && pressed && !tows,
                                .reload = held && channel == 0 && fighter.controls.reload};
        const Vehicle::Muzzle muzzle = in.muzzleOf(seat, gun, at);
        for (const Release &what : gun.weapon.update(seconds, hold)) {
            const Vehicle::Muzzle from = in.muzzleOf(seat, gun, at);
            Vehicle::shot(gun);
            release({fighter, from.place, from.way, in.velocity()}, gun.weapon, what);
        }
        tellWeapon(fighter, gun.weapon, muzzle.place);
    }
}

void Battle::updateVehicle(Vehicle &what, float seconds) {
    if (!what.alive() && !what.isDying()) {
        // A building stands again after a while.
        const float after = what.type().respawnTime;
        if (what.type().isBuilding() && after > 0 && what.deadTime() > after) {
            what.restore();
            tell(BattleEvent::Kind::kVehicleBack, what.place()).vehicle = what.id();
        }
        what.update(seconds, nullptr, _world, _water);
        return;
    }
    if (!what.type().ownWeapons.empty())
        updateDome(what);
    const Fighter *driver = what.driver() < 0 || what.type().isBuilding() ? nullptr : fighter(what.driver());
    const bool wasDying = what.isDying();
    what.update(seconds, driver ? &driver->controls : nullptr, Surroundings(*this, what.id()), _water);
    what.keepBetween(seconds, _flyHeights[0], _flyHeights[driver && driver->player ? 2 : 1]);
    for (const VehicleEvent event : what.takeEvents()) {
        BattleEvent &told = tell(BattleEvent::Kind::kVehicle, what.place());
        told.vehicle = what.id();
        told.vehicleEvent = event;
        if (event == VehicleEvent::kTrap)
            crush(what);
    }
    if (wasDying && !what.isDying()) {
        blowUp(what);
        return;
    }
    if (const float hit = what.takeCrash(); hit > 0)
        hurtVehicle(what, hit, kPlainScales, -1);
    runOver(what);
    if (driver && what.type().pilotRepair > 0)
        for (const Fighter::Carried &carried : driver->weapons)
            if (carried.weapon.type().kind == WeaponKind::kRepair)
                what.heal(carried.weapon.type().repairs[size_t(what.type().healthType)] * what.type().pilotRepair *
                          seconds);
    for (const Seat &seat : what.seats())
        if (Fighter *rider = seat.rider < 0 ? nullptr : fighter(seat.rider)) {
            rider->body.ride(what.seatFrame(seat), axisOf(what.viewOf(seat), 2), what.velocity());
            rider->controls.turn = 0;
            rider->controls.look = 0;
        }
}

bool Battle::hasCable(int vehicle) const {
    return std::any_of(_shots.begin(), _shots.end(), [&](const Shot &each) {
        return each.type->kind == OrdnanceKind::kCable && each.from == vehicle && !each.gone;
    });
}

// A trap kills all that's near and big enough (0x494052).
void Battle::crush(Vehicle &trap) {
    const MotionClass &motion = *trap.type().motion;
    const gfx::Vec3 middle = trap.nodeAt(motion.node);
    for (const auto &each : _vehicles)
        if (each.get() != &trap && each->type().radius > motion.smallest &&
            length(minus(each->middle(), middle)) < motion.radius + each->type().radius)
            hurtVehicle(*each, kLethal, kPlainScales, -1);
}

// A beast's dome is on while another that feeds it stands within its reach.
void Battle::updateDome(Vehicle &what) const {
    const auto weapon = [&](const Vehicle &of, WeaponKind kind) -> const WeaponClass * {
        for (const std::string &name : of.type().ownWeapons)
            if (const WeaponClass *found = _book.weapon(name, of.type().file); found && found->kind == kind)
                return found;
        return nullptr;
    };
    const WeaponClass *dome = what.alive() ? weapon(what, WeaponKind::kShield) : nullptr;
    const bool fed = dome && std::any_of(_vehicles.begin(), _vehicles.end(), [&](const auto &each) {
                         const WeaponClass *feeds = each->alive() ? weapon(*each, WeaponKind::kRepair) : nullptr;
                         return feeds && length(minus(each->place(), what.place())) < feeds->lockRange;
                     });
    what.dome = fed ? dome : nullptr;
}

void Battle::rebuild(Vehicle &what, float amount) {
    if (what.rebuild(amount))
        tell(BattleEvent::Kind::kVehicleBack, what.place()).vehicle = what.id();
}

void Battle::recharge(Vehicle &station) {
    const RechargeClass &gives = *station.type().recharge;
    bool any = false;
    for (const auto &each : _fighters) {
        if (!each->body.alive() || each->vehicle >= 0 ||
            length(minus(each->body.place(), station.place())) > gives.radius || areEnemies(station.team, each->team))
            continue;
        if (gives.soldierHealth > 0 && each->body.health() < each->body.type().maxHealth) {
            each->body.heal(gives.soldierHealth);
            any = true;
        }
        for (Fighter::Carried &carried : each->weapons)
            any = (gives.soldierAmmo > 0 && carried.weapon.addClips(gives.soldierAmmo)) || any;
    }
    for (const auto &each : _vehicles) {
        if (!each->alive() || each->type().recharge || areEnemies(station.team, each->team) ||
            length(minus(each->place(), station.place())) > gives.radius)
            continue;
        if (gives.vehicleHealth > 0 && !each->type().isBuilding() && each->health() < each->type().maxHealth) {
            each->heal(gives.vehicleHealth);
            any = true;
        }
        for (Seat &seat : each->seats())
            for (Gun &gun : seat.guns)
                any = (gives.vehicleAmmo > 0 && gun.weapon.addClips(gives.vehicleAmmo)) || any;
    }
    if (any)
        tell(BattleEvent::Kind::kRecharge, station.place()).vehicle = station.id();
}

void Battle::drop(const std::string &type, size_t file, const gfx::Vec3 &place) {
    const OrdnanceClass *known = _book.ordnance(type, file);
    if (!known)
        return;
    Shot shot;
    shot.id = _nextShot++;
    shot.type = known;
    shot.place = place;
    shot.health = known->maxHealth;
    shot.age = -kLastsLonger;
    _shots.push_back(shot);
}

// Those on foot in the way of something fast.
void Battle::runOver(Vehicle &what) {
    constexpr float kSlowest = 5;
    constexpr float kHurt = 20; // for each metre a second over that
    const gfx::Vec3 velocity = what.velocity();
    const float speed = length(velocity);
    if (speed < kSlowest || what.type().isBuilding())
        return;
    for (const auto &each : _fighters) {
        if (!each->body.alive() || each->vehicle >= 0)
            continue;
        const gfx::Vec3 middle = plus(each->body.place(), {0, 0.9f, 0});
        const gfx::Vec3 to = minus(middle, what.middle());
        if (length(to) > what.type().radius + what.type().height + 1 || dot(to, velocity) <= 0 ||
            what.ball(middle, 0.7f, Stops::kSoldiers).empty())
            continue;
        const gfx::Vec3 way = unit(velocity);
        const int by = what.driver();
        if (!hurt(*each, (speed - kSlowest) * kHurt, kPlainScales, 0, by, way))
            shove(*each, plus(times(way, speed * 0.5f), {0, 3, 0}));
    }
}

bool Battle::hurtVehicle(Vehicle &what, float amount, const std::array<float, kHealthTypes> &scales, int by) {
    const Fighter *who = fighter(by);
    const Fighter *front = what.driver() < 0 ? nullptr : fighter(what.driver());
    // As with soldiers (0x44eec0).
    const bool friendly = who && front && who != front && areFriends(who->team, front->team);
    if (friendly && front->player && !who->player)
        return false;
    const float lost = amount * scales[size_t(what.type().healthType)] * (friendly ? _friendlyFire : 1);
    if (!what.alive() || lost <= 0)
        return false;
    const bool broken = what.hurt(lost);
    BattleEvent &told =
        tell(broken ? BattleEvent::Kind::kVehicleBroken : BattleEvent::Kind::kVehicleHurt, what.middle());
    told.vehicle = what.id();
    told.by = by;
    told.amount = lost;
    if (!broken)
        return false;
    // Nobody lives through it.
    for (const Seat &seat : what.seats())
        if (Fighter *rider = seat.rider < 0 ? nullptr : fighter(seat.rider)) {
            if (what.type().isBuilding())
                leave(*rider);
            else
                hurt(*rider, kLethal, kPlainScales, 0, by, {0, 1, 0});
        }
    if (what.isDying()) {
        if (const ExplosionClass *first = _book.explosion(what.type().deathExplosion, what.type().file))
            explode(*first, what.middle(), {0, 1, 0}, by);
    } else {
        blowUp(what);
    }
    return true;
}

void Battle::blowUp(Vehicle &what) {
    const VehicleClass &type = what.type();
    BattleEvent &told = tell(BattleEvent::Kind::kVehicleGone, what.middle());
    told.vehicle = what.id();
    const bool fell = type.kind == VehicleClass::Kind::kWalker && !type.finalExplosion.empty();
    const gfx::Vec3 at = fell ? gfx::transformPoint(what.frame(), type.finalOffset)
                              : plus(gfx::transformPoint(what.frame(), type.explosionOffset), {0, 0.5f, 0});
    if (const ExplosionClass *last = _book.explosion(fell ? type.finalExplosion : type.explosion, type.file))
        explode(*last, at, {0, 1, 0}, -1);
}

} // namespace reluva::zero
