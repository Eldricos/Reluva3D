// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/worlds.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::zero {

/** What something hurt is, which weapons' scales go by. */
enum class HealthType : uint8_t { kPerson, kAnimal, kDroid, kVehicle, kBuilding };
constexpr size_t kHealthTypes = 5;

/** How a soldier holds themself. */
enum class Posture : uint8_t { kStand, kCrouch, kProne };
constexpr size_t kPostures = 3;

/** Where a class's camera is, for a posture, zoomed in or not. */
struct CameraView {
    gfx::Vec3 centre{0, 1.8f, 0}; ///< From the soldier's place, turned with them.
    gfx::Vec3 offset{0, 0, 3.5f}; ///< From there, along the view: right, up, back.
    float tilt = 0;               ///< How far the view looks down, in radians.
};

/** One of the weapons a class starts with. */
struct WeaponSlot {
    std::string weapon;
    int clips = 0;   ///< Beyond the one loaded; 0 also for what needs none.
    int channel = 0; ///< 0: the main trigger's, 1: the other's.
};

/** A class of soldier ("soldier") or a droideka ("walkerdroid"). */
struct SoldierClass {
    enum class Kind : uint8_t { kSoldier, kDroideka };
    enum class Jet : uint8_t { kNone, kLeap, kHover };

    std::string name;
    size_t file = 0; ///< The catalog's, where what it names is looked for first.
    Kind kind = Kind::kSoldier;
    std::string geometry;
    std::string texture;     ///< In place of its model's first; empty without one.
    std::string animations;  ///< A droideka's set of them.
    float rootScale = 1;     ///< Of how far its animations move its middle.
    std::string firstPerson; ///< The arms seen from the soldier's own eyes; empty without any.
    float firstPersonFov = 1.2217305f;
    float thirdPersonFov = 1.134464f;                       ///< Radians, both.
    std::array<std::array<CameraView, 2>, kPostures> views; ///< By posture, then zoomed.

    HealthType healthType = HealthType::kPerson;
    float maxHealth = 100;
    float addHealth = 0; ///< A second.
    bool capturesPosts = true;
    std::vector<WeaponSlot> weapons;

    float acceleration = 70;
    float speed = 9;       ///< Metres a second, forwards and backwards.
    float strafeSpeed = 7; ///< Sideways.
    float jump = 8;        ///< Metres a second, upwards.
    float bumpSpeed = 10;  ///< Hitting something faster than this hurts,
    float bumpScale = 1;   ///< by this times the square of what's over it.

    Jet jet = Jet::kNone;
    float jetJump = 0; ///< Metres a second, upwards, as it starts.
    float jetPush = 7;
    float jetRecharge = 0;    ///< Of a full tank, a second.
    float jetCost = 0.2f;     ///< The same, while it's on.
    float jetInitialCost = 0; ///< To start it.
    float jetLeast = 0.1f;    ///< It only starts with more than this left.
    std::string jetEffect;

    float ballSpeed = 10; ///< A droideka's, rolling.
    float ballTurn = 2;   ///< Radians a second.
    float ballAcceleration = 100;
    float ballRadius = 0.65f;

    std::string foley; ///< The class of its steps' sounds.
    std::string hurtSound;
    std::string deathSound;
    std::string stepSound;
    std::string engineSound;  ///< Of a jet pack, or a droideka.
    std::string turnOnSound;  ///< The same, starting; or a droideka's folding,
    std::string turnOffSound; ///< and unfolding.
    std::string mapIcon;      ///< Its texture on the map; empty for what isn't shown there.
    float mapScale = 1;       ///< Of that.
};

/** What a weapon does. */
enum class WeaponKind : uint8_t {
    kCannon,    ///< Shoots.
    kGrenade,   ///< Throws, harder the longer the trigger is held.
    kDispenser, ///< Drops.
    kLauncher,  ///< Shoots what follows a target.
    kRepair,
    kMelee,
    kShield,
    kRemote, ///< Sends a droid off.
    kOther,
};

struct WeaponCharge;

/** A class of weapon. */
struct WeaponClass {
    std::string name;
    size_t file = 0;
    WeaponKind kind = WeaponKind::kOther;
    std::string bank; ///< The animations for holding it: "rifle", "grenade".
    std::string geometry;
    std::string firstPersonGeometry;
    std::string firePoint = "hp_fire";
    std::string ordnance;
    std::string texture; ///< A lightsabre's blade's.
    std::string icon;    ///< Textures for who holds it: what's in their hands,
    std::string reticle; ///< what they aim with,
    std::string scope;   ///< and the upper left of what they look through, zoomed in.

    int rounds = 1; ///< In a clip; none (0 or below) for what overheats instead, or never runs out.
    float reloadTime = 0.6f;
    float heatPerShot = 0;
    float heatRecovery = 0;  ///< A second.
    float heatThreshold = 1; ///< Once overheated, it shoots again below this.
    bool single = true;      ///< Whether each shot needs the trigger pulled again.
    float pressedTime = 0;   ///< Held this long it's at full strength; 0: it doesn't matter.

    float shotDelay = 0.6f;
    float firstDelay = 0; ///< From the trigger to the shot.
    int salvos = 1;       ///< For one pull of the trigger.
    float salvoDelay = 0;
    int shots = 1; ///< At once.

    float yawSpread = 0; ///< Radians, either way.
    float pitchSpread = 0;
    float spreadPerShot = 0;
    float spreadRecovery = 0;
    float spreadThreshold = 0;
    float spreadLimit = 0;
    std::vector<std::array<float, 2>> pattern; ///< Where each shot of a salvo goes: up and to the side.
    std::array<float, kPostures> stillSpread{};
    std::array<float, kPostures> moveSpread{};

    float strengthLeast = 0; ///< Of the ordnance's speed, thrown with a tap,
    float strengthMost = 1;  ///< and held.
    float elevation = 0;     ///< How much above where it's aimed, in radians.
    int maxItems = 0;        ///< Left lying at once; 0: any number.

    float rangeLeast = 0; ///< How far off the computer's soldiers use it, in metres:
    float rangeBest = 0;  ///< where they like to be; 0 without a say,
    float rangeMost = 0;  ///< and the farthest; 0 without a say.
    bool forEnemies = true;
    std::array<bool, kHealthTypes> forTypes{true, true, true, true, true}; ///< What it's for shooting at.

    float zoom = 1;     ///< How many times nearer, at first,
    float zoomMost = 1; ///< and at most.
    float lockRange = 0;
    float lockAngle = 0; ///< Radians.
    float lockTime = 0;

    std::array<float, kHealthTypes> repairs{}; ///< Health a second.
    float shield = 0;                          ///< A shield's strength,
    float shieldOn = 0;                        ///< what it gains a second while on,
    float shieldOff = 0;                       ///< and while off.
    float shieldRadius = 1;
    float shieldHeight = 1; ///< How far up it goes: its radius, but for those over a field.
    gfx::Vec3 shieldOffset{};
    std::string shieldEffect;

    float swingTime = 0; ///< A lightsabre's hit comes this long into its swing.
    float swingLength = 0.7f;

    std::string flash; ///< "small_muzzle_flash"; empty without one.
    std::array<float, 4> flashColor{1, 1, 1, 1};
    std::array<float, 4> flashLight{};
    float flashLightRadius = 0;
    float flashLightLength = 0;
    std::string flashEffect;
    std::string discharge;

    std::string fireSound;
    std::string fireLoopSound;
    std::string emptySound;
    std::string reloadSound;
    std::string changeSound;
    std::string detachSound; ///< Of a cable let go of.
    std::string chargeSound;
    std::string overheatSound;
    std::string cooledSound;
    std::string hitSound;
    std::string swingSound;
    /** As who holds it jumps, lands, rolls, crouches, stands up and goes prone. */
    std::array<std::string, 6> moveSounds;

    /**
     * What it's like held longer: each a copy with what differs, from a
     * strength (0 to 1) on, the weakest first.
     */
    std::vector<WeaponCharge> charges;
    /** What it is at a strength. */
    const WeaponClass &at(float strength) const;
    /** Whether it uses rounds. */
    bool hasClip() const { return rounds > 0; }
};

/** A weapon as it is from some strength on. */
struct WeaponCharge {
    float from = 0;
    WeaponClass weapon;
};

/** How something shot moves and ends. */
enum class OrdnanceKind : uint8_t {
    kBolt,    ///< A laser's.
    kMissile, ///< Follows what it's locked on.
    kShell,   ///< Falls, and bounces.
    kSticky,  ///< The same, or sticks.
    kMine,    ///< Lies there until something steps on it.
    kPowerup, ///< Lies there until someone takes it.
    kArc,     ///< Lightning, from one target to the next.
    kDroid,
    kCable, ///< Holds on to a walker's legs.
};

/** A class of what weapons shoot, throw or drop. */
struct OrdnanceClass {
    std::string name;
    size_t file = 0;
    OrdnanceKind kind = OrdnanceKind::kBolt;
    std::string geometry;
    float life = 3; ///< Seconds; 0 without an end.
    float speed = 0;
    float gravity = 1; ///< Times the shells' own.
    float rebound = 0;
    float friction = 0;
    float damage = 0;
    float maxDamage = 0; ///< An arc's, at full strength.
    float push = 0;
    float shieldScale = 1;
    std::array<float, kHealthTypes> scales{1, 1, 1, 1, 1};
    std::string impactExplosion;
    std::string expireExplosion;
    std::string triggerExplosion; ///< A mine's.
    std::string deathExplosion;   ///< When it's shot itself.
    std::string trail;
    std::string effect;                       ///< Around it as it flies.
    std::array<std::string, 6> impactEffects; ///< By ImpactOn.
    std::string expireEffect;

    std::string laserTexture;
    std::array<float, 4> laserColor{1, 1, 1, 1};
    float laserLength = 3;
    float laserWidth = 0.1f;
    std::array<float, 4> lightColor{};
    float lightRadius = 0;

    float turnRate = 0; ///< A missile's, in radians a second.
    float waverRate = 0;
    float waverTurn = 0;
    std::array<bool, kHealthTypes> sticksTo{};
    bool sticksToGround = false;

    float maxHealth = 0; ///< A mine's.
    float triggerRadius = 1;
    float giveHealth = 0; ///< A power-up's.
    float giveAmmo = 0;   ///< In clips.
    std::string pickupSound;

    float coneLength = 0; ///< An arc's reach for its first target,
    float coneSine = 0;   ///< how far to the side of it, by distance,
    float firstRadius = 0;
    int mostTargets = 0;
    float jumpDeduction = 0;
    float leastDamage = 0;
    float jumpDistance = 0;
    std::string lightning;

    std::string sound; ///< While it flies.
    std::string impactSound;
    float cableLength = 45; ///< The most of a cable there is between two ends, in metres (0x4df058),
    float cableReach = 50;  ///< and how far it flies.
    std::string bounceSound;
};

/** What a shot hits, which effect shows by. */
enum class ImpactOn : uint8_t { kSoft, kRigid, kStatic, kTerrain, kWater, kShield };

/** A class of explosion. */
struct ExplosionClass {
    std::string name;
    size_t file = 0;
    float damage = 0;
    float damageInner = 0; ///< All of it within this,
    float damageOuter = 0; ///< and none beyond this.
    float push = 0;
    float pushInner = 0;
    float pushOuter = 0;
    std::array<float, kHealthTypes> scales{1, 1, 1, 1, 1};
    float shake = 0;
    float shakeLength = 0;
    float shakeInner = 0;
    float shakeOuter = 0;
    std::string effect;
    std::string waterEffect;
    std::string decal;
    std::array<float, 4> lightColor{};
    float lightRadius = 0;
    float lightLength = 0;
    std::string sound;
};

/** @name Taking what the game reads from a class's settings.
 *  @{ */
SoldierClass readSoldierClass(const ObjectClass &type);
WeaponClass readWeaponClass(const ObjectClass &type);
OrdnanceClass readOrdnanceClass(const ObjectClass &type);
ExplosionClass readExplosionClass(const ObjectClass &type);
/** @} */

/** How much of something is left at a distance: all within `inner`, none from `outer` on (0x49e110). */
float falloff(float distance, float inner, float outer);

struct VehicleClass;

/** A game's classes, each read once, as it's asked for; null where there's none. */
class ClassBook {
public:
    /** The catalog must outlive it. */
    explicit ClassBook(const Catalog &catalog) : _catalog(catalog) {}

    const SoldierClass *soldier(const std::string &name, size_t file);
    const WeaponClass *weapon(const std::string &name, size_t file);
    /** What's shot, or of the kinds that lie about. */
    const OrdnanceClass *ordnance(const std::string &name, size_t file);
    const ExplosionClass *explosion(const std::string &name, size_t file);
    /** A vehicle's or a gun's, with its model; null for any other thing's. */
    const VehicleClass *vehicle(const std::string &name, size_t file);

private:
    template<typename Class>
    using Shelf = std::map<const CatalogEntry *, std::unique_ptr<Class>>;
    template<typename Class>
    const Class *find(Shelf<Class> &shelf, uint32_t tag, const std::string &name, size_t file,
                      Class (*read)(const ObjectClass &));

    const Catalog &_catalog;
    Shelf<SoldierClass> _soldiers;
    Shelf<WeaponClass> _weapons;
    Shelf<OrdnanceClass> _ordnance;
    Shelf<ExplosionClass> _explosions;
    std::map<const CatalogEntry *, std::shared_ptr<const VehicleClass>> _vehicles;
};

} // namespace reluva::zero
