// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/media/battle_sounds.h"

#include "common/maths.h"
#include "engines/zero/battle/vectors.h"

namespace reluva::zero {

namespace {

// Whose loops are whose.
///@{
constexpr int kVehicles = 1 << 24;
constexpr int kTurrets = 1 << 25;
int ofShot(int id) {
    return -1 - id;
}
int ofVehicle(int id) {
    return kVehicles + id;
}
int ofTurret(int id, size_t seat, size_t way) {
    return kTurrets + (id * 8 + int(seat)) * 2 + int(way);
}
///@}

} // namespace

BattleSounds::~BattleSounds() {
    for (const auto &[key, loop] : _loops)
        _player.stop(loop.playing);
}

bool BattleSounds::knows(const std::string &name) {
    if (name.empty())
        return false;
    if (_player.settings().sounds().contains(hashName(name)))
        return true;
    _unknown.insert(name);
    return false;
}

void BattleSounds::play(const std::string &name, const gfx::Vec3 &place) {
    if (!knows(name))
        return;
    SoundPlace at;
    at.position = place;
    _player.play(hashName(name), at);
}

// Plays something over and over as long as this is called for it each update.
void BattleSounds::keep(int owner, const std::string &name, const gfx::Vec3 &place, const gfx::Vec3 &velocity) {
    if (!knows(name))
        return;
    Loop &loop = _loops[{owner, name}];
    loop.wanted = true;
    SoundPlace at;
    at.position = place;
    at.velocity = velocity;
    if (loop.playing != kNotPlayed && _player.isPlaying(loop.playing))
        _player.move(loop.playing, at);
    else
        loop.playing = _player.play(hashName(name), at);
    _player.setInput(loop.playing, "Speed", length(velocity));
}

const std::string &BattleSounds::groundUnder(const Fighter &fighter) {
    static const std::string kGround = Foley::kTerrain;
    constexpr float kAbout = 0.5f;
    const gfx::Vec3 &place = fighter.body.place();
    const std::optional<RayHit> hit =
        _field.world().ray(along(place, {0, 1, 0}, kAbout), along(place, {0, 1, 0}, -kAbout), Stops::kSoldiers);
    if (!hit || hit->object < 0 || size_t(hit->object) >= _field.objects().size())
        return kGround;
    const auto [it, added] = _grounds.try_emplace(hit->object, kGround);
    if (added) {
        const WorldObject &object = _field.objects()[size_t(hit->object)];
        ObjectClass own;
        own.properties = object.properties;
        std::string group = own.value("FoleyFXGroup");
        const CatalogEntry *entry = _catalog.find(tag("entc"), object.type, _file);
        LoadedChunk chunk;
        ObjectClass type;
        if (group.empty() && entry && !_catalog.load(*entry, chunk) && !readClass(chunk.chunk(), type))
            group = type.value("FoleyFXGroup");
        if (!group.empty())
            it->second = group.substr(0, group.find(' '));
    }
    return it->second;
}

void BattleSounds::playFoley(const Fighter &fighter, FoleyMove move) {
    if (const uint32_t sound = _foley.sound(groundUnder(fighter), fighter.body.type().foley, move)) {
        SoundPlace at;
        at.position = fighter.body.place();
        _player.play(sound, at);
    }
}

void BattleSounds::step(const Fighter &fighter, bool left) {
    const gfx::Vec3 &velocity = fighter.body.velocity();
    constexpr float kRuns = 3.5f; // metres a second
    if (maths::hypot(velocity[0], velocity[2]) > kRuns)
        playFoley(fighter, left ? FoleyMove::kLeftRun : FoleyMove::kRightRun);
    else
        playFoley(fighter, left ? FoleyMove::kLeftWalk : FoleyMove::kRightWalk);
}

void BattleSounds::takeSoldier(const Battle &battle, const BattleEvent &event) {
    const Fighter *fighter = battle.fighter(event.fighter);
    if (!fighter)
        return;
    const SoldierClass &type = fighter->body.type();
    static constexpr std::array<FoleyMove, 6> kMoves{FoleyMove::kJump,  FoleyMove::kLand,  FoleyMove::kRoll,
                                                     FoleyMove::kSquat, FoleyMove::kStand, FoleyMove::kProne};
    if (event.soldier == SoldierEvent::kJetOn) {
        play(type.turnOnSound, event.place);
    } else if (event.soldier == SoldierEvent::kFell) {
        playFoley(*fighter, FoleyMove::kBodyFall);
    } else {
        playFoley(*fighter, kMoves[size_t(event.soldier)]);
        if (const Weapon *weapon = fighter->shown())
            play(weapon->type().moveSounds[size_t(event.soldier)], event.place);
    }
}

void BattleSounds::takeWeapon(const Battle &battle, const BattleEvent &event) {
    const WeaponClass &type = *event.weapon;
    const Fighter *fighter = battle.fighter(event.fighter);
    const gfx::Vec3 place = fighter && fighter->vehicle < 0 ? battle.muzzleOf(*fighter) : event.place;
    switch (event.weaponEvent) {
    case WeaponEvent::kShot:
        play(type.fireSound, place);
        break;
    case WeaponEvent::kSwing:
        play(type.swingSound, place);
        break;
    case WeaponEvent::kEmpty:
        play(type.emptySound, place);
        break;
    case WeaponEvent::kReload:
        play(type.reloadSound, place);
        break;
    case WeaponEvent::kOverheat:
        play(type.overheatSound, place);
        break;
    case WeaponEvent::kCooled:
        play(type.cooledSound, place);
        break;
    case WeaponEvent::kCharge:
        play(type.chargeSound, place);
        break;
    case WeaponEvent::kReloaded:
        break;
    }
}

void BattleSounds::takeVehicle(const Battle &battle, const BattleEvent &event) {
    const Vehicle *vehicle = battle.vehicle(event.vehicle);
    if (!vehicle)
        return;
    const VehicleClass &type = vehicle->type();
    if (event.kind == BattleEvent::Kind::kVehicleBroken) {
        play(type.deathSound, event.place);
    } else if (event.kind == BattleEvent::Kind::kVehicleHurt) {
        play(type.hurtSound, event.place);
    } else if (event.kind == BattleEvent::Kind::kRecharge) {
        play(type.recharge ? type.recharge->sound : std::string(), event.place);
    } else if (event.kind == BattleEvent::Kind::kVehicle) {
        static const std::string kNone;
        const std::array<const std::string *, 7> sounds{&type.takeoffSound,
                                                        &type.landSound,
                                                        &type.collisionSound,
                                                        &type.stepSound,
                                                        &type.liftSound,
                                                        type.motion ? &type.motion->sound : &kNone,
                                                        &kNone};
        play(*sounds[size_t(event.vehicleEvent)], event.place);
    }
}

// Engines run while somebody drives.
void BattleSounds::keepVehicles(const Battle &battle) {
    for (const auto &vehicle : battle.vehicles()) {
        const VehicleClass &type = vehicle->type();
        const bool runs =
            !type.isBuilding() && vehicle->alive() && (vehicle->driver() >= 0 || vehicle->flight() != Flight::kLanded);
        if (runs)
            keep(ofVehicle(vehicle->id()), type.engineSound, vehicle->place(), vehicle->velocity());
        if (type.isBuilding() && vehicle->alive())
            keep(ofVehicle(vehicle->id()), type.ambientSound, vehicle->place(), {});
        if (bool &was = _running[vehicle->id()]; was != runs) {
            was = runs;
            play(runs ? type.turnOnSound : type.turnOffSound, vehicle->place());
        }
    }
    std::erase_if(_running, [&](const auto &item) { return !battle.vehicle(item.first); });
}

// A turret sounds louder and higher the faster it turns (0x49e8c0).
void BattleSounds::keepTurrets(float seconds, const Battle &battle) {
    constexpr float kGrows = 3; // a second: 0.1 each thirtieth
    constexpr float kFades = 10;
    if (seconds <= 0)
        return;
    for (const auto &vehicle : battle.vehicles())
        for (size_t i = 0; i < vehicle->seats().size(); ++i) {
            const Seat &seat = vehicle->seats()[i];
            const SeatClass &type = *seat.type;
            if (type.yawSound.empty() && type.pitchSound.empty())
                continue;
            const auto [it, added] = _aims.try_emplace({vehicle->id(), i}, Aim{seat.yaw, seat.pitch, {}});
            Aim &last = it->second;
            const std::array<float, 2> turned{std::abs(std::remainder(seat.yaw - last.yaw, 6.2831853f)),
                                              std::abs(seat.pitch - last.pitch)};
            last.yaw = seat.yaw;
            last.pitch = seat.pitch;
            const std::array<float, 2> most{type.turnRate, type.pitchRate};
            const std::array<const std::string *, 2> sounds{&type.yawSound, &type.pitchSound};
            const std::array<float, 2> slow{type.yawSoundPitch, type.pitchSoundPitch};
            for (size_t way = 0; way < 2; ++way) {
                const float speed = std::clamp(turned[way] / seconds / std::max(most[way], 0.01f), 0.0f, 1.0f);
                float &gain = last.gain[way];
                if (speed > gain)
                    gain = std::min(gain + kGrows * seconds, speed);
                else
                    gain = std::max(gain - kFades * seconds, speed);
                if (gain <= 0.001f || !vehicle->alive())
                    continue;
                const int owner = ofTurret(vehicle->id(), i, way);
                keep(owner, *sounds[way], vehicle->place(), vehicle->velocity());
                if (const auto loop = _loops.find({owner, *sounds[way]}); loop != _loops.end())
                    _player.tune(loop->second.playing, gain, slow[way] + (1 - slow[way]) * speed);
            }
        }
    std::erase_if(_aims, [&](const auto &item) { return !battle.vehicle(item.first.first); });
}

void BattleSounds::take(const Battle &battle, const BattleEvent &event) {
    using Kind = BattleEvent::Kind;
    const Fighter *fighter = battle.fighter(event.fighter);
    switch (event.kind) {
    case Kind::kSoldier:
        takeSoldier(battle, event);
        break;
    case Kind::kWeapon:
        if (event.weapon)
            takeWeapon(battle, event);
        break;
    case Kind::kImpact:
        play(event.ordnance ? event.ordnance->impactSound : std::string(), event.place);
        break;
    case Kind::kBounce:
        play(event.ordnance ? event.ordnance->bounceSound : std::string(), event.place);
        break;
    case Kind::kExpire:
        play(event.weapon ? event.weapon->detachSound : std::string(), event.place);
        break;
    case Kind::kExplosion:
        play(event.explosion ? event.explosion->sound : std::string(), event.place);
        break;
    case Kind::kHurt:
        play(fighter ? fighter->body.type().hurtSound : std::string(), event.place);
        break;
    case Kind::kDeath:
        play(fighter ? fighter->body.type().deathSound : std::string(), event.place);
        break;
    case Kind::kPickup:
        play(event.ordnance ? event.ordnance->pickupSound : std::string(), event.place);
        break;
    case Kind::kVehicle:
    case Kind::kVehicleHurt:
    case Kind::kVehicleBroken:
    case Kind::kRecharge:
        takeVehicle(battle, event);
        break;
    case Kind::kStrike:
        play(event.weapon ? event.weapon->hitSound : std::string(), event.place);
        break;
    default:
        break;
    }
}

void BattleSounds::update(float seconds, const Battle &battle, const std::vector<BattleEvent> &events) {
    for (const BattleEvent &event : events)
        take(battle, event);
    for (auto &[key, loop] : _loops)
        loop.wanted = false;
    for (const auto &fighter : battle.fighters()) {
        const Soldier &body = fighter->body;
        if (body.state() == SoldierState::kJet || (body.type().kind == SoldierClass::Kind::kDroideka && body.alive()))
            keep(fighter->id, body.type().engineSound, body.place(), body.velocity());
        if (SoldierState &last = _states[fighter->id]; last != body.state()) {
            last = body.state();
            if (last == SoldierState::kFold)
                play(body.type().turnOnSound, body.place());
            else if (last == SoldierState::kUnfold)
                play(body.type().turnOffSound, body.place());
        }
        const Weapon *weapon = battle.heldBy(*fighter);
        const bool pulled = fighter->controls.fire && (fighter->vehicle >= 0 || body.canFire());
        if (weapon && pulled && (weapon->state() == WeaponState::kFire || weapon->state() == WeaponState::kIdle))
            keep(fighter->id, weapon->type().fireLoopSound, body.place(), body.velocity());
    }
    keepVehicles(battle);
    keepTurrets(seconds, battle);
    for (const Shot &shot : battle.shots())
        if (!shot.resting)
            keep(ofShot(shot.id), shot.type->sound, shot.place, shot.velocity);
    std::erase_if(_loops, [&](const auto &item) {
        if (item.second.wanted)
            return false;
        _player.stop(item.second.playing);
        return true;
    });
}

} // namespace reluva::zero
