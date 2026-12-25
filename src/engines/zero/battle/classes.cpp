// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/classes.h"

#include "common/fs.h"
#include "common/maths.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <type_traits>
#include <utility>

namespace reluva::zero {

namespace {

constexpr float kDegree = 0.0174533f; // as the program has it

float number(const std::string &value) {
    return std::strtof(value.c_str(), nullptr);
}

int whole(const std::string &value) {
    return int(number(value));
}

float degrees(const std::string &value) {
    return number(value) * kDegree;
}

bool truth(const std::string &value) {
    return whole(value) != 0;
}

std::vector<float> numbers(const std::string &value) {
    std::vector<float> out;
    const char *at = value.c_str();
    char *end = nullptr;
    for (float v = std::strtof(at, &end); end != at; v = std::strtof(at, &end)) {
        out.push_back(v);
        at = end;
    }
    return out;
}

gfx::Vec3 vector(const std::string &value) {
    std::vector<float> all = numbers(value);
    all.resize(3);
    return {all[0], all[1], all[2]};
}

// Four numbers up to 255; without the fourth it's full.
std::array<float, 4> color(const std::string &value) {
    std::vector<float> all = numbers(value);
    if (all.size() == 3)
        all.push_back(255);
    all.resize(4);
    return {all[0] / 255, all[1] / 255, all[2] / 255, all[3] / 255};
}

// A sound's name, without what some have after it ("defer").
std::string firstWord(const std::string &value) {
    return value.substr(0, value.find(' '));
}

HealthType healthTypeOf(const std::string &value) {
    static constexpr const char *kNames[kHealthTypes] = {"person", "animal", "droid", "vehicle", "building"};
    for (size_t i = 0; i < kHealthTypes; ++i)
        if (fs::toLower(value) == kNames[i])
            return HealthType(i);
    return HealthType::kPerson;
}

// The setting for how much one kind is hurt; null for any other setting.
float *scaleOf(uint32_t property, std::array<float, kHealthTypes> &scales) {
    switch (property) {
    case hashName("PersonScale"):
        return &scales[0];
    case hashName("AnimalScale"):
        return &scales[1];
    case hashName("DroidScale"):
        return &scales[2];
    case hashName("VehicleScale"):
        return &scales[3];
    case hashName("BuildingScale"):
        return &scales[4];
    default:
        return nullptr;
    }
}

// The view a section of settings is about; null for split screens' and the like.
CameraView *viewOf(SoldierClass &out, const std::string &section) {
    static constexpr const char *kNames[kPostures] = {"stand", "crouch", "prone"};
    const std::string name = fs::toLower(section);
    for (size_t i = 0; i < kPostures; ++i) {
        if (name == kNames[i])
            return &out.views[i][0];
        if (name == std::string(kNames[i]) + "zoom")
            return &out.views[i][1];
    }
    return nullptr;
}

WeaponKind weaponKindOf(const std::string &base) {
    static constexpr struct {
        const char *name;
        WeaponKind kind;
    } kKinds[] = {
        {"cannon", WeaponKind::kCannon},       {"grenade", WeaponKind::kGrenade},   {"catapult", WeaponKind::kGrenade},
        {"dispenser", WeaponKind::kDispenser}, {"launcher", WeaponKind::kLauncher}, {"repair", WeaponKind::kRepair},
        {"melee", WeaponKind::kMelee},         {"shield", WeaponKind::kShield},     {"remote", WeaponKind::kRemote},
    };
    for (const auto &known : kKinds)
        if (fs::toLower(base) == known.name)
            return known.kind;
    return WeaponKind::kOther;
}

void takeSwing(const std::string &value, WeaponClass &out) {
    const std::vector<float> times = numbers(value);
    if (!times.empty())
        out.swingLength = times[0];
    if (times.size() > 1)
        out.swingTime = times[1];
    std::istringstream words(value);
    std::string word;
    while (words >> word)
        if (!std::isdigit(uint8_t(word[0])))
            out.swingSound = word;
}

// How a weapon looks and sounds.
void takeWeaponLook(uint32_t property, const std::string &value, WeaponClass &out) {
    switch (property) {
    case hashName("GeometryName"):
        out.geometry = value;
        break;
    case hashName("IconTexture"):
        out.icon = value;
        break;
    case hashName("ReticuleTexture"):
        out.reticle = value;
        break;
    case hashName("ScopeTexture"):
        out.scope = value;
        break;
    case hashName("HighResGeometry"):
        out.firstPersonGeometry = value;
        break;
    case hashName("FirePointName"):
        out.firePoint = value;
        break;
    case hashName("Texture"):
        out.texture = value;
        break;
    case hashName("MuzzleFlash"):
        out.flash = value;
        break;
    case hashName("FlashColor"):
        out.flashColor = color(value);
        break;
    case hashName("FlashLightColor"):
        out.flashLight = color(value);
        break;
    case hashName("FlashLightRadius"):
        out.flashLightRadius = number(value);
        break;
    case hashName("FlashLightDuration"):
        out.flashLightLength = number(value);
        break;
    case hashName("MuzzleFlashEffect"):
        out.flashEffect = value;
        break;
    case hashName("Discharge"):
        out.discharge = value;
        break;
    case hashName("ShieldEffect"):
        out.shieldEffect = value;
        break;
    case hashName("FireSound"):
        out.fireSound = firstWord(value);
        break;
    case hashName("FireLoopSound"):
        out.fireLoopSound = firstWord(value);
        break;
    case hashName("FireEmptySound"):
        out.emptySound = firstWord(value);
        break;
    case hashName("ReloadSound"):
        out.reloadSound = firstWord(value);
        break;
    case hashName("WeaponChangeSound"):
        out.changeSound = firstWord(value);
        break;
    case hashName("ChargeSound"):
        out.chargeSound = firstWord(value);
        break;
    case hashName("OverheatSound"):
        out.overheatSound = firstWord(value);
        break;
    case hashName("OverheatStopSound"):
        out.cooledSound = firstWord(value);
        break;
    case hashName("HitSound"):
        out.hitSound = firstWord(value);
        break;
    case hashName("JumpSound"):
        out.moveSounds[0] = firstWord(value);
        break;
    case hashName("LandSound"):
        out.moveSounds[1] = firstWord(value);
        break;
    case hashName("RollSound"):
        out.moveSounds[2] = firstWord(value);
        break;
    case hashName("SquatSound"):
        out.moveSounds[3] = firstWord(value);
        break;
    case hashName("StandSound"):
        out.moveSounds[4] = firstWord(value);
        break;
    case hashName("ProneSound"):
        out.moveSounds[5] = firstWord(value);
        break;
    default:
        break;
    }
}

void takeSpread(uint32_t property, const std::string &value, WeaponClass &out) {
    switch (property) {
    case hashName("YawSpread"):
        out.yawSpread = degrees(value);
        break;
    case hashName("PitchSpread"):
        out.pitchSpread = degrees(value);
        break;
    case hashName("ShotPatternPitchYaw"): {
        std::vector<float> way = numbers(value);
        way.resize(2);
        out.pattern.push_back({way[0] * kDegree, way[1] * kDegree});
        break;
    }
    case hashName("SpreadPerShot"):
        out.spreadPerShot = degrees(value);
        break;
    case hashName("SpreadRecoverRate"):
        out.spreadRecovery = degrees(value);
        break;
    case hashName("SpreadThreshold"):
        out.spreadThreshold = degrees(value);
        break;
    case hashName("SpreadLimit"):
        out.spreadLimit = degrees(value);
        break;
    case hashName("StandStillSpread"):
        out.stillSpread[0] = degrees(value);
        break;
    case hashName("StandMoveSpread"):
        out.moveSpread[0] = degrees(value);
        break;
    case hashName("CrouchStillSpread"):
        out.stillSpread[1] = degrees(value);
        break;
    case hashName("CrouchMoveSpread"):
        out.moveSpread[1] = degrees(value);
        break;
    case hashName("ProneStillSpread"):
        out.stillSpread[2] = degrees(value);
        break;
    case hashName("ProneMoveSpread"):
        out.moveSpread[2] = degrees(value);
        break;
    default:
        break;
    }
}

// What only some kinds of weapon have.
void takeSpecial(uint32_t property, const std::string &value, WeaponClass &out) {
    switch (property) {
    case hashName("MinStrength"):
        out.strengthLeast = number(value);
        break;
    case hashName("MaxStrength"):
        out.strengthMost = number(value);
        break;
    case hashName("ShotElevate"):
        out.elevation = number(value);
        break;
    case hashName("MaxItems"):
        out.maxItems = whole(value);
        break;
    case hashName("SoldierHealth"):
        out.repairs[0] = number(value);
        break;
    case hashName("DroidHealth"):
        out.repairs[2] = number(value);
        break;
    case hashName("VehicleHealth"):
        out.repairs[3] = number(value);
        break;
    case hashName("BuildingHealth"):
        out.repairs[4] = number(value);
        break;
    case hashName("MaxShield"):
        out.shield = number(value);
        break;
    case hashName("AddShield"):
        out.shieldOn = number(value);
        break;
    case hashName("AddShieldOff"):
        out.shieldOff = number(value);
        break;
    case hashName("ShieldRadius"):
        out.shieldRadius = number(value);
        break;
    case hashName("ShieldOffset"):
        out.shieldOffset = vector(value);
        break;
    case hashName("SwingTime"):
        takeSwing(value, out);
        break;
    default:
        break;
    }
}

// What the computer's soldiers use it for (0x4e3916).
void takeUse(uint32_t property, const std::string &value, WeaponClass &out) {
    switch (property) {
    case hashName("MinRange"):
        out.rangeLeast = number(value);
        break;
    case hashName("OptimalRange"):
        out.rangeBest = number(value);
        break;
    case hashName("MaxRange"):
        out.rangeMost = number(value);
        break;
    case hashName("TargetEnemy"):
        out.forEnemies = truth(value);
        break;
    case hashName("TargetPerson"):
        out.forTypes[size_t(HealthType::kPerson)] = truth(value);
        break;
    case hashName("TargetAnimal"):
        out.forTypes[size_t(HealthType::kAnimal)] = truth(value);
        break;
    case hashName("TargetDroid"):
        out.forTypes[size_t(HealthType::kDroid)] = truth(value);
        break;
    case hashName("TargetVehicle"):
        out.forTypes[size_t(HealthType::kVehicle)] = truth(value);
        break;
    case hashName("TargetBuilding"):
        out.forTypes[size_t(HealthType::kBuilding)] = truth(value);
        break;
    default:
        break;
    }
}

void takeWeapon(uint32_t property, const std::string &value, WeaponClass &out) {
    constexpr float kLeastTime = 0.01f; // of the program's
    switch (property) {
    case hashName("AnimationBank"):
        out.bank = fs::toLower(value);
        break;
    case hashName("OrdnanceName"):
        out.ordnance = value;
        break;
    case hashName("RoundsPerClip"):
        out.rounds = whole(value);
        break;
    case hashName("ReloadTime"):
        out.reloadTime = std::max(number(value), kLeastTime);
        break;
    case hashName("HeatPerShot"):
        out.heatPerShot = number(value);
        break;
    case hashName("HeatRecoverRate"):
        out.heatRecovery = number(value);
        break;
    case hashName("HeatThreshold"):
        out.heatThreshold = number(value);
        break;
    case hashName("TriggerSingle"):
        out.single = truth(value);
        break;
    case hashName("MaxPressedTime"):
        out.pressedTime = number(value);
        break;
    case hashName("ShotDelay"):
        out.shotDelay = std::max(number(value), kLeastTime);
        break;
    case hashName("InitialSalvoDelay"):
        out.firstDelay = number(value);
        break;
    case hashName("SalvoCount"):
        out.salvos = whole(value);
        break;
    case hashName("SalvoDelay"):
        out.salvoDelay = number(value);
        break;
    case hashName("ShotsPerSalvo"):
        out.shots = whole(value);
        break;
    case hashName("ZoomMin"):
        out.zoom = number(value) != 0 ? number(value) : 1;
        break;
    case hashName("ZoomMax"):
        out.zoomMost = number(value) != 0 ? number(value) : 1;
        break;
    case hashName("LockOnRange"):
        out.lockRange = number(value);
        break;
    case hashName("LockOnAngle"):
        out.lockAngle = degrees(value);
        break;
    case hashName("LockTime"):
        out.lockTime = number(value);
        break;
    default:
        takeSpread(property, value, out);
        takeSpecial(property, value, out);
        takeWeaponLook(property, value, out);
        takeUse(property, value, out);
        break;
    }
}

OrdnanceKind ordnanceKindOf(const std::string &base) {
    static constexpr struct {
        const char *name;
        OrdnanceKind kind;
    } kKinds[] = {
        {"bolt", OrdnanceKind::kBolt},           {"bullet", OrdnanceKind::kMissile},
        {"missile", OrdnanceKind::kMissile},     {"shell", OrdnanceKind::kShell},
        {"grenade", OrdnanceKind::kShell},       {"sticky", OrdnanceKind::kSticky},
        {"mine", OrdnanceKind::kMine},           {"powerupitem", OrdnanceKind::kPowerup},
        {"emitterordnance", OrdnanceKind::kArc}, {"droid", OrdnanceKind::kDroid},
    };
    for (const auto &known : kKinds)
        if (fs::toLower(base) == known.name)
            return known.kind;
    return OrdnanceKind::kBolt;
}

void takeOrdnanceEnd(uint32_t property, const std::string &value, OrdnanceClass &out) {
    switch (property) {
    case hashName("Explosion"):
    case hashName("ExplosionName"):
        out.impactExplosion = out.expireExplosion = value;
        break;
    case hashName("ExplosionImpact"):
        out.impactExplosion = value;
        break;
    case hashName("ExplosionExpire"):
        out.expireExplosion = value;
        break;
    case hashName("ExplosionTrigger"):
        out.triggerExplosion = value;
        break;
    case hashName("ExplosionDeath"):
        out.deathExplosion = value;
        break;
    case hashName("ImpactEffect"):
        out.impactEffects.fill(value);
        break;
    case hashName("ImpactEffectSoft"):
        out.impactEffects[size_t(ImpactOn::kSoft)] = value;
        break;
    case hashName("ImpactEffectRigid"):
        out.impactEffects[size_t(ImpactOn::kRigid)] = value;
        break;
    case hashName("ImpactEffectStatic"):
        out.impactEffects[size_t(ImpactOn::kStatic)] = value;
        break;
    case hashName("ImpactEffectTerrain"):
        out.impactEffects[size_t(ImpactOn::kTerrain)] = value;
        break;
    case hashName("ImpactEffectWater"):
        out.impactEffects[size_t(ImpactOn::kWater)] = value;
        break;
    case hashName("ImpactEffectShield"):
        out.impactEffects[size_t(ImpactOn::kShield)] = value;
        break;
    case hashName("ExpireEffect"):
        out.expireEffect = value;
        break;
    default:
        break;
    }
}

void takeOrdnanceLook(uint32_t property, const std::string &value, OrdnanceClass &out) {
    switch (property) {
    case hashName("GeometryName"):
        out.geometry = value;
        break;
    case hashName("OrdnanceEffect"):
        out.effect = value;
        break;
    case hashName("TrailEffect"):
        out.trail = value;
        break;
    case hashName("LaserTexture"):
        out.laserTexture = value;
        break;
    case hashName("LaserGlowColor"):
        out.laserColor = color(value);
        break;
    case hashName("LaserLength"):
        out.laserLength = number(value);
        break;
    case hashName("LaserWidth"):
        out.laserWidth = number(value);
        break;
    case hashName("LightColor"):
        out.lightColor = color(value);
        break;
    case hashName("LightRadius"):
        out.lightRadius = number(value);
        break;
    case hashName("LightningEffect"):
        out.lightning = value;
        break;
    case hashName("OrdnanceSound"):
        out.sound = firstWord(value);
        break;
    case hashName("CollisionSound"):
        out.impactSound = firstWord(value);
        break;
    case hashName("CollisionOtherSound"):
        out.bounceSound = firstWord(value);
        break;
    case hashName("PowerupSound"):
        out.pickupSound = firstWord(value);
        break;
    default:
        break;
    }
}

void takeStick(uint32_t property, const std::string &value, OrdnanceClass &out) {
    switch (property) {
    case hashName("StickPerson"):
        out.sticksTo[0] = truth(value);
        break;
    case hashName("StickAnimal"):
        out.sticksTo[1] = truth(value);
        break;
    case hashName("StickDroid"):
        out.sticksTo[2] = truth(value);
        break;
    case hashName("StickVehicle"):
        out.sticksTo[3] = truth(value);
        break;
    case hashName("StickBuilding"):
        out.sticksTo[4] = truth(value);
        break;
    case hashName("StickTerrain"):
        out.sticksToGround = truth(value);
        break;
    default:
        break;
    }
}

// What only some kinds of ordnance have.
void takeOrdnanceSpecial(uint32_t property, const std::string &value, OrdnanceClass &out) {
    switch (property) {
    case hashName("TurnRate"):
        out.turnRate = number(value);
        break;
    case hashName("WaverRate"):
        out.waverRate = number(value);
        break;
    case hashName("WaverTurn"):
        out.waverTurn = number(value);
        break;
    case hashName("MaxHealth"):
        out.maxHealth = number(value);
        break;
    case hashName("TriggerRadius"):
        out.triggerRadius = number(value);
        break;
    case hashName("SoldierHealth"):
        out.giveHealth = number(value);
        break;
    case hashName("SoldierAmmo"):
        out.giveAmmo = number(value);
        break;
    case hashName("ConeLength"):
        out.coneLength = number(value);
        break;
    case hashName("ConeAngle"):
        out.coneSine = maths::sin(number(value) * 0.5f * kDegree);
        break;
    case hashName("FirstRadius"):
        out.firstRadius = number(value);
        break;
    case hashName("MaxTargets"):
        out.mostTargets = whole(value);
        break;
    case hashName("JumpDeduction"):
        out.jumpDeduction = number(value);
        break;
    case hashName("DamageThreshold"):
        out.leastDamage = number(value);
        break;
    case hashName("MaxJumpDistance"):
        out.jumpDistance = number(value);
        break;
    default:
        takeStick(property, value, out);
        break;
    }
}

void takeOrdnance(uint32_t property, const std::string &value, OrdnanceClass &out) {
    switch (property) {
    case hashName("LifeSpan"):
        out.life = number(value);
        break;
    case hashName("Velocity"):
        out.speed = number(value);
        break;
    case hashName("Gravity"):
        out.gravity = number(value);
        break;
    case hashName("Rebound"):
        out.rebound = number(value);
        break;
    case hashName("Friction"):
        out.friction = number(value);
        break;
    case hashName("Damage"):
        out.damage = number(value);
        break;
    case hashName("MaxDamage"):
        out.maxDamage = number(value);
        break;
    case hashName("Push"):
        out.push = number(value);
        break;
    case hashName("ShieldScale"):
        out.shieldScale = number(value);
        break;
    case hashName("HealthScale"): // what's alive, and droids (0x4d585a)
        std::fill_n(out.scales.begin(), 3, number(value));
        break;
    case hashName("ArmorScale"): // vehicles and buildings (0x4d580d)
        std::fill(out.scales.begin() + 3, out.scales.end(), number(value));
        break;
    default:
        if (float *scale = scaleOf(property, out.scales))
            *scale = number(value);
        takeOrdnanceSpecial(property, value, out);
        takeOrdnanceEnd(property, value, out);
        takeOrdnanceLook(property, value, out);
        break;
    }
}

void takeJet(uint32_t property, const std::string &value, SoldierClass &out) {
    switch (property) {
    case hashName("JetJump"):
        out.jetJump = number(value);
        if (out.jet == SoldierClass::Jet::kNone)
            out.jet = SoldierClass::Jet::kLeap;
        break;
    case hashName("JetType"):
        if (fs::toLower(value) == "hover")
            out.jet = SoldierClass::Jet::kHover;
        break;
    case hashName("JetPush"):
        out.jetPush = number(value);
        break;
    case hashName("JetEffect"):
        out.jetEffect = value;
        break;
    case hashName("JetFuelRechargeRate"):
        out.jetRecharge = number(value);
        break;
    case hashName("JetFuelCost"):
        out.jetCost = number(value);
        break;
    case hashName("JetFuelInitialCost"):
        out.jetInitialCost = number(value);
        break;
    case hashName("JetFuelMinBorder"):
        out.jetLeast = number(value);
        break;
    default:
        break;
    }
}

// The weapon a numbered setting is about ("WeaponAmmo2"); null for another setting.
WeaponSlot *slotOf(uint32_t property, const char *setting, std::vector<WeaponSlot> &weapons) {
    constexpr size_t kMost = 8;
    for (size_t i = 0; i < kMost; ++i)
        if (property == hashName(setting + std::to_string(i + 1))) {
            if (weapons.size() <= i)
                weapons.resize(i + 1);
            return &weapons[i];
        }
    // A droideka's aren't numbered, but come in sections.
    return property == hashName(setting) && !weapons.empty() ? &weapons.back() : nullptr;
}

void takeWeapons(uint32_t property, const std::string &value, SoldierClass &out) {
    if (property == hashName("WeaponSection"))
        out.weapons.resize(std::max(size_t(std::max(0, whole(value))), out.weapons.size()));
    else if (WeaponSlot *named = slotOf(property, "WeaponName", out.weapons))
        named->weapon = value;
    else if (WeaponSlot *filled = slotOf(property, "WeaponAmmo", out.weapons))
        filled->clips = whole(value);
    else if (WeaponSlot *moved = slotOf(property, "WeaponChannel", out.weapons))
        moved->channel = whole(value);
}

void takeSoldierLook(uint32_t property, const std::string &value, SoldierClass &out) {
    switch (property) {
    case hashName("GeometryName"):
        out.geometry = value;
        break;
    case hashName("SkeletonRootScale"):
        out.rootScale = number(value);
        break;
    case hashName("OverrideTexture"):
        out.texture = value;
        break;
    case hashName("AnimationName"):
        out.animations = value;
        break;
    case hashName("EngineSound"):
        out.engineSound = value;
        break;
    case hashName("TurnOnSound"):
        out.turnOnSound = value;
        break;
    case hashName("TurnOffSound"):
        out.turnOffSound = value;
        break;
    case hashName("MapTexture"):
        out.mapIcon = value;
        break;
    case hashName("MapScale"):
        out.mapScale = number(value);
        break;
    case hashName("FirstPerson"): // its level's place, then the model
        out.firstPerson = value.substr(value.find(';') + 1);
        break;
    case hashName("FirstPersonFOV"):
        out.firstPersonFov = degrees(value);
        break;
    case hashName("ThirdPersonFOV"):
        out.thirdPersonFov = degrees(value);
        break;
    case hashName("FoleyFXClass"):
        out.foley = value;
        break;
    case hashName("HurtSound"):
        out.hurtSound = firstWord(value);
        break;
    case hashName("DeathSound"):
        out.deathSound = firstWord(value);
        break;
    case hashName("Footstep0Sound"):
        out.stepSound = firstWord(value);
        break;
    default:
        break;
    }
}

void takeSoldier(uint32_t property, const std::string &value, SoldierClass &out) {
    switch (property) {
    case hashName("HealthType"):
        out.healthType = healthTypeOf(value);
        break;
    case hashName("MaxHealth"):
        out.maxHealth = number(value);
        break;
    case hashName("AddHealth"):
        out.addHealth = number(value);
        break;
    case hashName("CapturePosts"):
        out.capturesPosts = truth(value);
        break;
    case hashName("Acceleraton"): // spelt so in the files
        out.acceleration = number(value);
        break;
    case hashName("MaxSpeed"):
        out.speed = number(value);
        break;
    case hashName("MaxStrafeSpeed"):
        out.strafeSpeed = number(value);
        break;
    case hashName("CollisionThreshold"):
        out.bumpSpeed = number(value);
        break;
    case hashName("CollisionScale"):
        out.bumpScale = number(value);
        break;
    case hashName("BallMoveSpeed"):
        out.ballSpeed = number(value);
        break;
    case hashName("BallTurnSpeed"):
        out.ballTurn = number(value);
        break;
    case hashName("BallAcceleration"):
        out.ballAcceleration = number(value);
        break;
    case hashName("BallRadius"):
        out.ballRadius = number(value);
        break;
    default:
        takeJet(property, value, out);
        takeWeapons(property, value, out);
        takeSoldierLook(property, value, out);
        break;
    }
}

} // namespace

float falloff(float distance, float inner, float outer) {
    if (distance <= inner)
        return 1;
    return distance < outer ? (outer - distance) / (outer - inner) : 0;
}

const WeaponClass &WeaponClass::at(float strength) const {
    const WeaponClass *out = this;
    for (const auto &[from, charge] : charges)
        if (strength >= from)
            out = &charge;
    return *out;
}

SoldierClass readSoldierClass(const ObjectClass &type) {
    SoldierClass out;
    out.name = type.name;
    if (fs::toLower(type.base) == "walkerdroid")
        out.kind = SoldierClass::Kind::kDroideka;
    // As the program starts them (0x48d690).
    out.views[0].fill({{0, 1.8f, 0}, {0, 0, 4.5f}, 0});
    out.views[1].fill({{0, 1.2f, 0}, {0, 0, 3.5f}, 0});
    out.views[2].fill({{0, 0.3f, 0}, {0, 0, 2.5f}, 0});
    CameraView *view = nullptr;
    for (const auto &[property, value] : type.properties) {
        if (property == hashName("CAMERASECTION"))
            view = viewOf(out, value);
        else if (view && property == hashName("TrackCenter"))
            view->centre = vector(value);
        else if (view && property == hashName("TrackOffset"))
            view->offset = vector(value);
        else if (view && property == hashName("TiltValue"))
            view->tilt = degrees(value);
        else
            takeSoldier(property, value, out);
    }
    return out;
}

WeaponClass readWeaponClass(const ObjectClass &type) {
    WeaponClass out;
    out.name = type.name;
    out.kind = weaponKindOf(type.base);
    // Where the settings are for: the weapon, then each of its charges in turn.
    std::vector<WeaponCharge> charges;
    for (const auto &[property, value] : type.properties) {
        if (property == hashName("NextCharge"))
            charges.push_back({number(value), charges.empty() ? out : charges.back().weapon});
        else
            takeWeapon(property, value, charges.empty() ? out : charges.back().weapon);
    }
    out.charges = std::move(charges);
    return out;
}

OrdnanceClass readOrdnanceClass(const ObjectClass &type) {
    OrdnanceClass out;
    out.name = type.name;
    out.kind = ordnanceKindOf(type.base);
    if (out.kind == OrdnanceKind::kMine)
        out.life = 0;
    for (const auto &[property, value] : type.properties)
        takeOrdnance(property, value, out);
    if (out.kind != OrdnanceKind::kArc && out.maxDamage > 0)
        out.damage = out.maxDamage; // two names for it
    return out;
}

ExplosionClass readExplosionClass(const ObjectClass &type) {
    ExplosionClass out;
    out.name = type.name;
    for (const auto &[property, value] : type.properties) {
        switch (property) {
        case hashName("Damage"):
            out.damage = number(value);
            break;
        case hashName("DamageRadius"):
            out.damageInner = out.damageOuter = number(value);
            break;
        case hashName("DamageRadiusInner"):
            out.damageInner = number(value);
            break;
        case hashName("DamageRadiusOuter"):
            out.damageOuter = number(value);
            break;
        case hashName("Push"):
            out.push = number(value);
            break;
        case hashName("PushRadius"):
            out.pushInner = out.pushOuter = number(value);
            break;
        case hashName("PushRadiusInner"):
            out.pushInner = number(value);
            break;
        case hashName("PushRadiusOuter"):
            out.pushOuter = number(value);
            break;
        case hashName("Shake"):
            out.shake = number(value);
            break;
        case hashName("ShakeLength"):
            out.shakeLength = number(value);
            break;
        case hashName("ShakeRadiusInner"):
            out.shakeInner = number(value);
            break;
        case hashName("ShakeRadiusOuter"):
            out.shakeOuter = number(value);
            break;
        case hashName("Effect"):
            out.effect = value;
            break;
        case hashName("WaterEffect"):
            out.waterEffect = value;
            break;
        case hashName("Decal"):
            out.decal = value;
            break;
        case hashName("LightColor"):
            out.lightColor = color(value);
            break;
        case hashName("LightRadius"):
            out.lightRadius = number(value);
            break;
        case hashName("LightDuration"):
            out.lightLength = number(value);
            break;
        case hashName("SoundProperty"):
            out.sound = firstWord(value);
            break;
        default:
            if (float *scale = scaleOf(property, out.scales))
                *scale = number(value);
            break;
        }
    }
    return out;
}

template<typename Class>
const Class *ClassBook::find(Shelf<Class> &shelf, uint32_t tag, const std::string &name, size_t file,
                             Class (*read)(const ObjectClass &)) {
    const CatalogEntry *entry = name.empty() ? nullptr : _catalog.find(tag, name, file);
    if (!entry)
        return nullptr;
    const auto [it, added] = shelf.try_emplace(entry);
    if (added) {
        LoadedChunk loaded;
        ObjectClass type;
        if (!_catalog.load(*entry, loaded) && !readClass(loaded.chunk(), type)) {
            it->second = std::make_unique<Class>(read(type));
            it->second->file = entry->file;
            if constexpr (std::is_same_v<Class, WeaponClass>)
                for (auto &[strength, charge] : it->second->charges)
                    charge.file = entry->file;
        }
    }
    return it->second.get();
}

const SoldierClass *ClassBook::soldier(const std::string &name, size_t file) {
    return find(_soldiers, tag("entc"), name, file, readSoldierClass);
}

const WeaponClass *ClassBook::weapon(const std::string &name, size_t file) {
    return find(_weapons, tag("wpnc"), name, file, readWeaponClass);
}

const OrdnanceClass *ClassBook::ordnance(const std::string &name, size_t file) {
    if (const OrdnanceClass *shot = find(_ordnance, tag("ordc"), name, file, readOrdnanceClass))
        return shot;
    return find(_ordnance, tag("entc"), name, file, readOrdnanceClass);
}

const ExplosionClass *ClassBook::explosion(const std::string &name, size_t file) {
    return find(_explosions, tag("expc"), name, file, readExplosionClass);
}

} // namespace reluva::zero
