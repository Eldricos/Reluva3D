// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/vehicle_class.h"

#include "common/fs.h"
#include "common/maths.h"
#include "engines/zero/battle/settings.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/formats/catalog.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace reluva::zero {

namespace {

std::optional<VehicleClass::Kind> kindOf(const std::string &base) {
    const std::string name = fs::toLower(base);
    if (name == "hover" || name == "commandhover")
        return VehicleClass::Kind::kHover;
    if (name == "flyer")
        return VehicleClass::Kind::kFlyer;
    if (name == "walker" || name == "commandwalker")
        return VehicleClass::Kind::kWalker;
    if (name == "armedbuilding" || name == "powerupstation" || name == "trap" || name == "animatedprop" ||
        name == "commandarmedanimatedbuilding")
        return VehicleClass::Kind::kBuilding;
    return std::nullopt;
}

MoverSize sizeOf(const std::string &value) {
    const std::string name = fs::toLower(value);
    if (name == "soldier")
        return MoverSize::kSoldier;
    if (name == "hover")
        return MoverSize::kHover;
    if (name == "small")
        return MoverSize::kSmall;
    return name == "huge" ? MoverSize::kHuge : MoverSize::kMedium;
}

std::array<float, 2> limits(const std::string &value) {
    const std::vector<float> given = numbers(value);
    if (given.empty())
        return {0, 0};
    return {given[0] * kDegree, given[given.size() > 1 ? 1 : 0] * kDegree};
}

// Goes through a class's settings in their order: which seat, weapon,
// aimer and barrel each is for goes by what came before it.
class Reader {
public:
    explicit Reader(VehicleClass &out) : _out(out) {}

    void read(const ObjectClass &type) {
        _seat = &_out.seats.emplace_back();
        const std::string base = fs::toLower(type.base);
        if (base == "powerupstation")
            _out.recharge.emplace();
        if (base == "trap" || base.find("animated") != std::string::npos)
            _out.motion.emplace().isTrap = base == "trap";
        _out.breaks = base != "animatedprop" && base != "trap";
        for (const auto &[property, value] : type.properties)
            if (!section(property, value) && !weapon(property, value) && !seat(property, value) &&
                !movement(property, value) && !damage(property, value) && !recharge(property, value) &&
                !motion(property, value))
                whole(property, value);
        for (SeatClass &each : _out.seats)
            finish(each);
        // A building's body has no controls.
        if (_out.isBuilding())
            _out.seats.erase(_out.seats.begin());
        std::erase_if(_out.seats, [&](const SeatClass &each) {
            if (each.isAutomatic)
                for (const MountedWeapon &weapon : each.weapons)
                    _out.ownWeapons.push_back(weapon.weapon);
            return each.isAutomatic;
        });
    }

private:
    bool inBody() const { return _seat == &_out.seats.front(); }

    bool section(uint32_t property, const std::string &value) {
        switch (property) {
        case hashName("FLYERSECTION"):
        case hashName("WALKERSECTION"):
        case hashName("BUILDINGSECTION"): {
            _inChunk = false;
            _channel = 0;
            _inWeapon = false;
            if (fs::toLower(value) == "body") {
                _seat = &_out.seats.front();
                return true;
            }
            _seat = &_out.seats.emplace_back();
            return true;
        }
        case hashName("CHUNKSECTION"):
            _inChunk = true;
            _out.chunks.emplace_back();
            return true;
        case hashName("WeaponSection"):
            _channel = std::clamp(whole(value) - 1, 0, 1);
            _inWeapon = false;
            return true;
        case hashName("NextAimer"):
            mounted().aimers.emplace_back();
            return true;
        case hashName("NextBarrel"):
            aimer().barrels.emplace_back();
            return true;
        default:
            return false;
        }
    }

    // The weapon settings are for, made with the first of them.
    MountedWeapon &mounted() {
        if (!_inWeapon) {
            _inWeapon = true;
            MountedWeapon made;
            made.channel = _channel;
            made.aimers.emplace_back();
            _seat->weapons.push_back(std::move(made));
        }
        return _seat->weapons.back();
    }
    AimerClass &aimer() { return mounted().aimers.back(); }
    AimerClass::Barrel &barrel() {
        AimerClass &on = aimer();
        if (on.barrels.empty())
            on.barrels.emplace_back();
        return on.barrels.back();
    }

    bool weapon(uint32_t property, const std::string &value) {
        switch (property) {
        case hashName("WeaponName"):
            mounted().weapon = value;
            return true;
        case hashName("WeaponAmmo"):
            mounted().clips = zero::whole(value);
            return true;
        case hashName("AimerNodeName"):
            aimer().node = value;
            return true;
        case hashName("AimerPitchLimits"):
            aimer().limits.pitch = limits(value);
            return true;
        case hashName("AimerYawLimits"):
            aimer().limits.yaw = limits(value);
            return true;
        case hashName("HierarchyLevel"):
            aimer().carriesNext = zero::whole(value) > 0;
            return true;
        case hashName("BarrelNodeName"):
            barrel().node = value;
            return true;
        case hashName("BarrelRecoil"):
            barrel().recoil = number(value);
            return true;
        case hashName("FirePointName"):
        case hashName("FireNodeName"):
            barrel().fireNode = value;
            return true;
        default:
            return false;
        }
    }

    bool seat(uint32_t property, const std::string &value) {
        SeatClass &out = *_seat;
        switch (property) {
        case hashName("VehiclePosition"):
            out.label = value;
            return true;
        case hashName("TurretYawSound"):
            out.yawSound = firstWord(value);
            return true;
        case hashName("TurretPitchSound"):
            out.pitchSound = firstWord(value);
            return true;
        case hashName("TurretYawSoundPitch"):
            out.yawSoundPitch = number(value);
            return true;
        case hashName("TurretPitchSoundPitch"):
            out.pitchSoundPitch = number(value);
            return true;
        case hashName("EyePointOffset"):
            out.eye = vector(value);
            return true;
        case hashName("TrackCenter"):
            out.centre = vector(value);
            return true;
        case hashName("TrackOffset"):
            out.offset = vector(value);
            return true;
        case hashName("CockpitTension"):
            out.insideTension = number(value);
            return true;
        case hashName("TiltValue"):
            out.tilt = degrees(value);
            return true;
        case hashName("FirstPersonFOV"):
            out.firstPersonFov = degrees(value);
            return true;
        case hashName("ThirdPersonFOV"):
            out.thirdPersonFov = degrees(value);
            return true;
        case hashName("FirstPerson"):
            // The file it's in, then the model's name.
            out.firstPerson = value.substr(value.find(';') + 1);
            return true;
        case hashName("TurretNodeName"):
            out.turretNode = value;
            return true;
        case hashName("PitchLimits"):
            out.limits.pitch = limits(value);
            return true;
        case hashName("YawLimits"):
            out.limits.yaw = limits(value);
            return true;
        case hashName("PitchTurnFactor"):
            out.pitchFactor = number(value);
            return true;
        case hashName("YawTurnFactor"):
            out.yawFactor = number(value);
            return true;
        case hashName("PilotPosition"):
        case hashName("AnimatedPilotPosition"):
            out.pilotNode = value;
            return true;
        case hashName("PilotAnimation"):
            out.pilot = SeatClass::Pilot::kAnimated;
            out.pose = "human_" + value;
            return true;
        case hashName("Pilot9Pose"):
            out.pilot = SeatClass::Pilot::kPosed;
            out.pose = "human_" + value;
            return true;
        case hashName("IsPilotExposed"):
        case hashName("PilotExposed"):
            out.isExposed = truth(value);
            return true;
        case hashName("AutoFire"):
            out.isAutomatic = truth(value);
            return true;
        case hashName("CapturePosts"):
            out.capturesPosts = truth(value);
            return true;
        case hashName("MaxTurnSpeed"):
        case hashName("TurnRate"):
            if (inBody())
                return false;
            out.turnRate = number(value);
            return true;
        case hashName("MaxPitchSpeed"):
        case hashName("PitchRate"):
            if (inBody())
                return false;
            out.pitchRate = number(value);
            return true;
        case hashName("TurnFilter"):
        case hashName("PitchFilter"):
            return !inBody(); // a gun answers at once
        default:
            return false;
        }
    }

    bool movement(uint32_t property, const std::string &value) {
        const auto set = [&](float &to) {
            to = number(value);
            return true;
        };
        const bool walks = _out.kind == VehicleClass::Kind::kWalker;
        switch (property) {
        case hashName("Acceleration"):
        case hashName("Acceleraton"): // as the program itself spells it for the others
            return set(_out.acceleration);
        case hashName("Deceleration"):
            return set(_out.deceleration);
        case hashName("ForwardSpeed"):
            return set(_out.forwardSpeed);
        case hashName("ReverseSpeed"):
            return set(_out.reverseSpeed);
        case hashName("StrafeSpeed"):
        case hashName("MaxStrafeSpeed"):
            return set(_out.strafeSpeed);
        case hashName("MinSpeed"):
            return set(_out.minSpeed);
        case hashName("MidSpeed"):
            return set(_out.midSpeed);
        case hashName("MaxSpeed"):
            return set(_out.maxSpeed);
        case hashName("TurnRate"):
            return walks || set(_out.turnRate);
        case hashName("MaxTurnSpeed"):
            return set(_out.turnRate);
        case hashName("SpinRate"):
            return set(_out.spinRate);
        case hashName("TurnFilter"):
            return walks || set(_out.turnFilter);
        case hashName("PitchRate"):
            return set(_out.pitchRate);
        case hashName("PitchFilter"):
            return set(_out.pitchFilter);
        case hashName("StoppedTurnSpeed"):
            return set(_out.standingTurn);
        case hashName("TEMP_AnimationSpeed"):
            return set(_out.animationSpeed);
        case hashName("SetAltitude"):
            return set(_out.altitude);
        case hashName("GravityScale"):
            return set(_out.gravity);
        case hashName("LiftSpring"):
            return set(_out.liftSpring);
        case hashName("LiftDamp"):
            return set(_out.liftDamp);
        case hashName("Traction"):
            return set(_out.traction);
        case hashName("LevelSpring"):
            return set(_out.levelSpring);
        case hashName("VelocitySpring"):
            return set(_out.velocitySpring);
        case hashName("VelocityDamp"):
            return set(_out.velocityDamp);
        case hashName("OmegaXSpring"):
            return set(_out.pitchSpring);
        case hashName("OmegaXDamp"):
            return set(_out.pitchDamp);
        case hashName("OmegaZSpring"):
            return set(_out.rollSpring);
        case hashName("OmegaZDamp"):
            return set(_out.rollDamp);
        case hashName("ThrustPitchAngle"):
            return set(_out.thrustPitch);
        case hashName("StrafeRollAngle"):
            return set(_out.strafeRoll);
        case hashName("BankAngle"):
            return set(_out.bank);
        case hashName("BankFilter"):
            return set(_out.bankFilter);
        case hashName("TakeoffTime"):
            return set(_out.takeoffTime);
        case hashName("TakeoffSpeed"):
            return set(_out.takeoffSpeed);
        case hashName("TakeoffHeight"):
            return set(_out.takeoffHeight);
        case hashName("LandingTime"):
            return set(_out.landingTime);
        case hashName("LandingSpeed"):
            return set(_out.landingSpeed);
        case hashName("LandedHeight"):
            return set(_out.landedHeight);
        case hashName("WaterDamageInterval"):
            return set(_out.waterInterval);
        case hashName("WaterDamageAmount"):
            return set(_out.waterDamage);
        case hashName("CollisionScale"):
            return set(_out.crashScale);
        case hashName("CollisionThreshold"):
            return set(_out.crashSpeed);
        case hashName("AddSpringBody"): {
            const std::vector<float> given = numbers(value);
            if (given.size() < 4)
                return true;
            // Away from the ground, until told otherwise (0x472750).
            const auto away = [](float from) { return from > 0.1f ? -1.0f : from < -0.1f ? 1.0f : 0.0f; };
            _out.springs.push_back({.place = {given[0], given[1], given[2]},
                                    .radius = given[3],
                                    .length = given[3] / 2,
                                    .pitch = away(given[2]),
                                    .roll = away(given[0])});
            return true;
        }
        case hashName("BodySpringLength"):
            return _out.springs.empty() || set(_out.springs.back().length);
        case hashName("BodyOmegaXSpringFactor"):
            return _out.springs.empty() || set(_out.springs.back().pitch);
        case hashName("BodyOmegaZSpringFactor"):
            return _out.springs.empty() || set(_out.springs.back().roll);
        default:
            return false;
        }
    }

    bool damage(uint32_t property, const std::string &value) {
        std::vector<DamageEffect> &effects = _out.damage;
        switch (property) {
        case hashName("DamageStartPercent"):
            effects.emplace_back().from = number(value) / 100;
            return true;
        case hashName("DamageStopPercent"):
            if (!effects.empty())
                effects.back().to = number(value) / 100;
            return true;
        case hashName("DamageEffect"):
            if (!effects.empty())
                effects.back().effect = value;
            return true;
        case hashName("DamageAttachPoint"):
            if (!effects.empty())
                effects.back().node = value;
            return true;
        case hashName("ChunkGeometryName"):
            if (_inChunk)
                _out.chunks.back().geometry = value;
            return true;
        case hashName("ChunkSpeed"):
            if (_inChunk)
                _out.chunks.back().speed = number(value);
            return true;
        case hashName("ChunkUpFactor"):
            if (_inChunk)
                _out.chunks.back().upwards = number(value);
            return true;
        case hashName("ChunkOmega"):
            if (_inChunk)
                _out.chunks.back().omega = vector(value);
            return true;
        case hashName("ChunkTrailEffect"):
            if (_inChunk)
                _out.chunks.back().trail = value;
            return true;
        case hashName("Explosion"):
        case hashName("ExplosionName"):
        case hashName("ExplosionDestruct"):
            _out.explosion = value;
            return true;
        case hashName("ExplosionOffset"):
            _out.explosionOffset = vector(value);
            return true;
        case hashName("DeathAnimationExplosion"):
            _out.deathExplosion = value;
            return true;
        case hashName("DeathAnimationExplosionTime"):
            _out.deathExplosionTime = number(value);
            return true;
        case hashName("FinalExplosion"):
            _out.finalExplosion = value;
            return true;
        case hashName("FinalExplosionOffset"):
            _out.finalOffset = vector(value);
            return true;
        case hashName("DestroyedGeometryName"):
            _out.wreck = value;
            return true;
        default:
            return false;
        }
    }

    bool recharge(uint32_t property, const std::string &value) {
        if (!_out.recharge)
            return false;
        const auto set = [&](float &to) {
            to = number(value);
            return true;
        };
        switch (property) {
        case hashName("PowerupDelay"):
            return set(_out.recharge->delay);
        case hashName("SoldierHealth"):
            return set(_out.recharge->soldierHealth);
        case hashName("SoldierAmmo"):
            return set(_out.recharge->soldierAmmo);
        case hashName("VehicleHealth"):
            return set(_out.recharge->vehicleHealth);
        case hashName("VehicleAmmo"):
            return set(_out.recharge->vehicleAmmo);
        case hashName("PowerupSound"):
            _out.recharge->sound = firstWord(value);
            return true;
        default:
            return false;
        }
    }

    // Of a trap (0x492b60), and of a machine (0x4815c0).
    bool motion(uint32_t property, const std::string &value) {
        if (!_out.motion)
            return false;
        MotionClass &out = *_out.motion;
        const auto text = [&](std::string &to) {
            to = firstWord(value);
            return true;
        };
        const auto set = [&](float &to) {
            to = number(value);
            return true;
        };
        switch (property) {
        case hashName("IdleAnimation"):
            return text(out.idle);
        case hashName("Animation"):
            return out.idle.empty() ? text(out.idle) : true;
        case hashName("DeathAnimation"):
            return text(out.death);
        case hashName("TriggerAnimation"):
            return text(out.act);
        case hashName("BuildAnimation"):
            return text(out.mend);
        case hashName("AnimationTrigger"):
            // The animation, the node, and how near.
            if (const std::vector<std::string> given = words(value); given.size() >= 3) {
                out.act = given[0];
                out.node = given[1];
                out.radius = number(given[2]);
            }
            return true;
        case hashName("IdleDelay"):
            return set(out.pause);
        case hashName("TriggerRadius"):
            return set(out.radius);
        case hashName("MinEnemyRadius"):
            return set(out.smallest);
        case hashName("TriggerTeam"):
            return text(out.sides[0]);
        case hashName("ResetTeam"):
            return text(out.sides[1]);
        case hashName("DeathTime"):
            return set(out.strikesAt);
        case hashName("DeathEffect"):
            return text(out.effect);
        case hashName("DeathEffectOffset"):
            out.effectOffset = vector(value);
            return true;
        case hashName("BuildPoint"):
            return text(out.buildNode);
        case hashName("BuildModelOdf"):
            return text(out.buildSign);
        case hashName("TriggerSound"):
            return text(out.sound);
        case hashName("DisableForCloneWars"):
            out.notWithClones = truth(value);
            return true;
        default:
            return false;
        }
    }

    void whole(uint32_t property, const std::string &value) {
        const auto text = [&](std::string &to) { to = firstWord(value); };
        switch (property) {
        case hashName("GeometryName"):
            return text(_out.geometry);
        case hashName("AnimationName"):
            return text(_out.animations);
        case hashName("Label"):
            _out.label = value;
            return;
        case hashName("MapTexture"):
            return text(_out.mapIcon);
        case hashName("MapScale"):
            _out.mapScale = number(value);
            return;
        case hashName("HealthTexture"):
        case hashName("StatusTexture"):
            return text(_out.healthIcon);
        case hashName("HealthType"):
            _out.healthType = healthTypeOf(value);
            return;
        case hashName("MaxHealth"):
            _out.maxHealth = number(value);
            return;
        case hashName("AddHealth"):
            _out.addHealth = number(value);
            return;
        case hashName("PilotSkillRepairScale"):
            _out.pilotRepair = number(value);
            return;
        case hashName("RespawnTime"):
            _out.respawnTime = number(value);
            return;
        case hashName("AvailableForAnyTeam"):
            _out.anySide = truth(value);
            return;
        case hashName("ReserveOneForPlayer"):
            _out.keepsForPlayer = truth(value);
            return;
        case hashName("AISizeType"):
            _out.size = sizeOf(value);
            return;
        case hashName("SpawnPointLocation"):
            if (const std::vector<float> at = numbers(value); at.size() >= 3)
                _out.spawns.push_back({{at[0], at[1], at[2]}, at.size() > 3 ? at[3] * kDegree : 0});
            return;
        case hashName("ValueBleed"):
            _out.bleedValue = zero::whole(value);
            return;
        case hashName("StompEffect"):
            return text(_out.stompEffect);
        case hashName("ThrustEffect"):
            _out.thrusts.emplace_back().effect = firstWord(value);
            return;
        case hashName("ThrustAttachPoint"):
            if (!_out.thrusts.empty())
                _out.thrusts.back().node = value;
            return;
        case hashName("ThrustAttachOffset"):
            if (!_out.thrusts.empty())
                _out.thrusts.back().offset = vector(value);
            return;
        case hashName("WakeEffect"):
            return text(_out.wakeEffect);
        case hashName("WaterEffect"):
            return text(_out.waterEffect);
        case hashName("EngineSound"):
            return text(_out.engineSound);
        case hashName("TurnOnSound"):
            return text(_out.turnOnSound);
        case hashName("TurnOffSound"):
            return text(_out.turnOffSound);
        case hashName("TakeoffSound"):
            return text(_out.takeoffSound);
        case hashName("LandSound"):
            return text(_out.landSound);
        case hashName("DeathSound"):
            return text(_out.deathSound);
        case hashName("HurtSound"):
            return text(_out.hurtSound);
        case hashName("AmbientSound"):
            // After the side it's for, if any, which is the same for all.
            if (const std::vector<std::string> given = words(value); !given.empty())
                _out.ambientSound = given[given.size() >= 2 && given[0].size() == 3 ? 1 : 0];
            return;
        case hashName("VehicleCollisionSound"):
            return text(_out.collisionSound);
        case hashName("FootstepSound0"):
        case hashName("FootstepSound1"):
            return text(_out.stepSound);
        case hashName("HydraulicSound"):
            return text(_out.liftSound);
        default:
            return;
        }
    }

    static int whole(const std::string &value) { return zero::whole(value); }

    static void finish(SeatClass &seat) {
        std::erase_if(seat.weapons, [](const MountedWeapon &each) { return each.weapon.empty(); });
        for (MountedWeapon &weapon : seat.weapons)
            for (AimerClass &aimer : weapon.aimers)
                if (aimer.barrels.empty() && !aimer.carriesNext)
                    aimer.barrels.emplace_back();
    }

    VehicleClass &_out;
    SeatClass *_seat = nullptr;
    int _channel = 0;
    bool _inWeapon = false;
    bool _inChunk = false;
};

} // namespace

bool isVehicle(const ObjectClass &type) {
    return kindOf(type.base).has_value();
}

VehicleClass readVehicleClass(const ObjectClass &type) {
    VehicleClass out;
    out.name = type.name;
    out.kind = kindOf(type.base).value_or(VehicleClass::Kind::kBuilding);
    out.isPost = fs::toLower(type.base).starts_with("command");
    out.healthType = out.isBuilding() ? HealthType::kBuilding : HealthType::kVehicle;
    out.settings = type;
    Reader(out).read(type);
    out.isPost = out.isPost && !out.spawns.empty();
    // It's its own model that lies there.
    if (out.motion)
        out.wreck.clear();
    return out;
}

void takeVehicleModel(VehicleClass &type, Skeleton skeleton, CollisionModel model) {
    type.skeleton = std::move(skeleton);
    type.facing.clear();
    for (const gfx::Mat4 &bone : type.skeleton.restPose()) {
        const gfx::Vec3 ahead = axisOf(bone, 2);
        // Nothing that turns points up or down.
        const bool level = maths::hypot(ahead[0], ahead[2]) > 0.5f;
        type.facing.push_back(level ? maths::atan2(ahead[0], ahead[2]) : 0);
    }
    type.shapes = model.shapes;
    type.stops = shapeStops(type.settings, model.shapes);
    placeShapes(model.shapes, type.skeleton);
    CollisionWorld solid;
    solid.addObject(model, type.settings, frameOf({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {}), 0);
    solid.finish();
    type.solid = std::make_shared<const CollisionWorld>(std::move(solid));

    // How far it reaches, and the balls among its shapes.
    float reach = 0;
    float top = 0;
    const auto within = [&](const gfx::Vec3 &at, float round) {
        reach = std::max(reach, maths::hypot(at[0], at[2]) + round);
        top = std::max(top, at[1] + round);
    };
    for (const CollisionMesh &mesh : model.meshes)
        for (const gfx::Vec3 &point : mesh.points)
            within(point, 0);
    // Those named for buildings and the ground, or else what holds it up, or
    // else those for other vehicles.
    type.bumpers.clear();
    std::vector<VehicleClass::Bumper> spare;
    std::vector<uint32_t> forGround;
    for (const auto &[property, value] : type.settings.properties)
        if (property == hashName("BuildingCollision") || property == hashName("TerrainCollision"))
            forGround.push_back(hashName(value));
    for (size_t i = 0; i < model.shapes.size(); ++i) {
        const CollisionShape &shape = model.shapes[i];
        const bool ball = shape.kind == CollisionShape::Kind::kSphere;
        const float round = ball ? shape.size[0] : std::max({shape.size[0], shape.size[1], shape.size[2]});
        within(originOf(shape.place), round);
        const bool chosen = std::find(forGround.begin(), forGround.end(), hashName(shape.name)) != forGround.end();
        if (ball && chosen)
            type.bumpers.push_back({originOf(shape.place), round});
        else if (ball && (type.stops[i] & uint8_t(Stops::kVehicles)))
            spare.push_back({originOf(shape.place), round});
    }
    if (type.bumpers.empty())
        for (const VehicleClass::SpringBody &each : type.springs)
            type.bumpers.push_back({each.place, each.radius});
    if (type.bumpers.empty())
        type.bumpers = std::move(spare);
    if (reach > 0) {
        type.radius = reach;
        type.height = top;
    }
    if (type.bumpers.empty()) {
        constexpr float kSlim = 0.6f;
        const float round = std::max(0.5f, std::min(type.radius * kSlim, type.height / 2));
        type.bumpers.push_back({{0, std::max(round, type.height / 2), 0}, round});
    }
}

void loadVehicleModel(const Catalog &catalog, VehicleClass &type) {
    LoadedChunk loaded;
    Skeleton skeleton;
    if (const CatalogEntry *entry = catalog.find(tag("skel"), type.geometry, type.file);
        entry && !catalog.load(*entry, loaded) && readSkeleton(loaded.chunk(), skeleton))
        skeleton = {};
    takeVehicleModel(type, std::move(skeleton), loadCollision(catalog, type.geometry, type.file));
    if (!type.wreck.empty()) {
        CollisionModel model = loadCollision(catalog, type.wreck, type.file);
        placeShapes(catalog, type.wreck, type.file, model);
        CollisionWorld solid;
        solid.addObject(model, {}, frameOf({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {}), 0);
        solid.finish();
        type.wreckSolid = std::make_shared<const CollisionWorld>(std::move(solid));
    }
    if (type.motion && !type.wreckSolid && !type.motion->isTrap)
        type.wreckSolid = type.solid; // its body lies there
    if (type.motion && !type.motion->buildSign.empty())
        if (const CatalogEntry *entry = catalog.find(tag("entc"), type.motion->buildSign, type.file)) {
            ObjectClass sign;
            type.motion->buildSign.clear();
            if (!catalog.load(*entry, loaded) && !readClass(loaded.chunk(), sign))
                for (const auto &[property, value] : sign.properties)
                    if (property == hashName("GeometryName"))
                        type.motion->buildSign = value;
        }
    if (type.kind != VehicleClass::Kind::kWalker && !type.motion)
        return;
    if (const CatalogEntry *entry = catalog.find(tag("zaa_"), type.animations, type.file);
        entry && !catalog.load(*entry, loaded) && readAnimations(loaded.chunk(), type.walk))
        type.walk = {};
}

} // namespace reluva::zero
