// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/classes.h"
#include "engines/zero/battle/collision_world.h"
#include "engines/zero/formats/animations.h"
#include "engines/zero/formats/models.h"
#include "engines/zero/formats/routes.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::zero {

/** How far something turns from straight ahead, in radians; down and to the right are more. */
struct AimLimits {
    std::array<float, 2> pitch{-0.785398f, 0.785398f}; // (0x4d1980)
    std::array<float, 2> yaw{-0.523599f, 0.523599f};
};

/** Part of a vehicle that turns to where its weapon is aimed. */
struct AimerClass {
    /** One of its barrels. */
    struct Barrel {
        std::string node;     ///< What jumps back as it shoots; empty without one.
        std::string fireNode; ///< Where its shots come from; the aimer's own node without one.
        float recoil = 0;     ///< How far back, in metres.
    };

    std::string node;
    AimLimits limits;
    bool carriesNext = false; ///< Whether it only turns the one after it, and has no barrel.
    std::vector<Barrel> barrels;
};

/** A weapon of a seat's. */
struct MountedWeapon {
    std::string weapon;
    int clips = 0;   ///< Beyond the one loaded.
    int channel = 0; ///< 0: the main trigger's, 1: the other's.
    std::vector<AimerClass> aimers;
};

/** Somewhere to sit in a vehicle: at its controls, a gun or just along for the ride. */
struct SeatClass {
    enum class Pilot : uint8_t {
        kHidden,
        kAnimated, ///< Moves by the animation `pose`.
        kPosed,    ///< Is held in a frame of `pose` by which way they aim: 3 across by 3 up and down.
    };

    std::string label;                ///< Its name's key: "common.vehiclepositions.pilot".
    gfx::Vec3 eye{};                  ///< From the seat's middle, turned with it.
    gfx::Vec3 centre{};               ///< The same, what a camera outside looks at,
    gfx::Vec3 offset{};               ///< and from there, along the view: right, up, back.
    float tilt = 0;                   ///< How far that looks down, in radians.
    float firstPersonFov = 0.837758f; ///< Radians, both (0x4b1610).
    float thirdPersonFov = 0.837758f;
    std::string firstPerson; ///< The inside, as seen from the eye.
    float insideTension = 0; ///< How fast that turns after the view, a second; 0 for with it.

    std::string turretNode; ///< What turns with it; empty for the vehicle itself.
    AimLimits limits{{0, 0}, {0, 0}};
    float turnRate = 1; ///< Radians a second, at full tilt, of a gun's.
    float pitchRate = 1;
    float pitchFactor = 1; ///< How much of its aim the turret takes on.
    float yawFactor = 1;

    Pilot pilot = Pilot::kHidden;
    std::string pilotNode; ///< Where they sit.
    std::string pose;
    bool isExposed = false; ///< Whether they can be shot.
    bool capturesPosts = false;
    /** What sounds while it turns across and up or down, and how high when it turns slowly (0 to 1). */
    ///@{
    std::string yawSound;
    std::string pitchSound;
    float yawSoundPitch = 1;
    float pitchSoundPitch = 1;
    ///@}
    bool isAutomatic = false; ///< Whether its weapons work by themselves, and nobody sits there.
    std::vector<MountedWeapon> weapons;
};

/** What a vehicle shows once it's hurt enough. */
struct DamageEffect {
    float from = 1; ///< Shows from this much of its health down,
    float to = 0;   ///< to this.
    std::string effect;
    std::string node; ///< Empty for its middle.
};

/** A piece a vehicle breaks into. */
struct ChunkClass {
    std::string geometry;
    float speed = 5;   ///< Metres a second, outwards,
    float upwards = 0; ///< and as much more up.
    gfx::Vec3 omega{}; ///< Radians a second, at most, about each axis.
    std::string trail;
};

/** What a recharge droid gives those near it, each time. */
struct RechargeClass {
    float delay = 1;  ///< Seconds between two times.
    float radius = 5; ///< Metres.
    float soldierHealth = 0;
    float soldierAmmo = 0; ///< In clips,
    float vehicleHealth = 0;
    float vehicleAmmo = 0; ///< these too.
    std::string sound;
};

/** How something that stands on a map moves: a beast, a trap or a machine. */
struct MotionClass {
    std::string idle;                   ///< The animation it does over and over,
    std::string act;                    ///< what it does as something comes near,
    std::string mend;                   ///< as it's made whole again,
    std::string death;                  ///< and as it dies.
    float pause = 0;                    ///< Seconds between two times of the first.
    std::string node;                   ///< What has to be come near to; empty for its place,
    float radius = 3;                   ///< how near, in metres (0x49233d),
    float smallest = 0;                 ///< and how big they have to be: their radius.
    std::array<std::string, 2> sides{}; ///< Who sets it off, and who can mend it: "imp"; empty or "all" for anyone.
    bool isTrap = false;                ///< Whether it's spent once it has acted, until it's mended.
    float strikesAt = 0;                ///< Seconds into that, when a trap kills those near.
    std::string effect;
    gfx::Vec3 effectOffset{};
    std::string buildNode; ///< Where a trap is mended,
    std::string buildSign; ///< and the class of what shows that.
    std::string sound;
    bool notWithClones = false; ///< Whether it stands still where the Republic or the CIS fights.
};

/** Where a flyer's thrust shows. */
struct ThrustEffect {
    std::string effect;
    std::string node;
    gfx::Vec3 offset{};
};

/** A class of vehicle, or of what else stands on a map and can be broken: a fixed gun, a recharge droid. */
struct VehicleClass {
    enum class Kind : uint8_t { kHover, kFlyer, kWalker, kBuilding };

    std::string name;
    size_t file = 0;
    Kind kind = Kind::kBuilding;
    bool isPost = false; ///< Whether soldiers come from it, as from a post.
    std::string geometry;
    std::string wreck; ///< What's left of a building; empty for nothing.
    std::string animations;
    std::string label; ///< Its name's key, or its name.
    std::string mapIcon;
    std::string healthIcon;
    float mapScale = 1;

    HealthType healthType = HealthType::kVehicle;
    float maxHealth = 100;
    float addHealth = 0;   ///< A second.
    float pilotRepair = 0; ///< More a second for who's at its controls and can repair, as a part of what they can.
    float respawnTime = 0; ///< Seconds until a building is whole again; 0: only repaired.
    bool anySide = false;  ///< Whether any side's soldiers can take it.
    bool keepsForPlayer = false;  ///< Whether the computer's soldiers leave the last seat to the player.
    std::vector<SeatClass> seats; ///< The first is at its controls, but for buildings'.
    std::optional<RechargeClass> recharge;
    std::optional<MotionClass> motion;
    std::vector<std::string> ownWeapons; ///< Those it uses with nobody in it.
    bool breaks = true;                  ///< Whether anything can hurt it.

    /** Which of its shapes stop what: a class's own settings, as the map's things have them. */
    ObjectClass settings;
    MoverSize size = MoverSize::kMedium; ///< Which routes are wide enough for it.

    float acceleration = 5;
    float deceleration = 7;
    float forwardSpeed = 10;
    float reverseSpeed = 5;
    float strafeSpeed = 0;
    float turnRate = 1;   ///< Radians a second, as fast as it goes,
    float spinRate = 1;   ///< and standing still.
    float turnFilter = 5; ///< Of what's left to its turn, a second.
    float pitchRate = 1;
    float pitchFilter = 5;

    /** A ball that holds a hover up, on a spring. */
    struct SpringBody {
        gfx::Vec3 place{};
        float radius = 1;
        float length = 1; ///< How far the spring goes in.
        float pitch = 0;  ///< Of what it turns it by, the nose down,
        float roll = 0;   ///< and to its left side down.
    };
    std::vector<SpringBody> springs;
    float altitude = 0.5f; ///< A hover's without those, in metres.
    float gravity = 1;
    float liftSpring = 10;
    float liftDamp = 3;
    float traction = 20;
    float levelSpring = 5;
    float velocitySpring = 4;
    float velocityDamp = 2.5f;
    float pitchSpring = 3;
    float pitchDamp = 2;
    float rollSpring = 3;
    float rollDamp = 2;
    float thrustPitch = 0; ///< Leaning with its controls, in radians,
    float strafeRoll = 0;
    float bank = 0; ///< and with its turns.
    float bankFilter = 3;

    float minSpeed = 0; ///< A flyer's, slowed all it can be,
    float midSpeed = 0; ///< left alone,
    float maxSpeed = 0; ///< and at full thrust.
    float takeoffTime = 1;
    float takeoffSpeed = 5;
    float takeoffHeight = 5;
    float landingTime = 1;
    float landingSpeed = 5;
    float landedHeight = 0;

    float standingTurn = 0; ///< A walker's radians a second, turning where it stands.
    float animationSpeed = 1;
    float waterInterval = 0; ///< In deep water it's hurt this often, in seconds,
    float waterDamage = 0;   ///< this much.
    std::string stompEffect;

    float crashSpeed = 5; ///< Hitting something faster than this hurts,
    float crashScale = 1; ///< by this times the square of what's over it.

    std::string explosion;
    gfx::Vec3 explosionOffset{};
    std::string deathExplosion; ///< As a walker begins to fall,
    float deathExplosionTime = 0;
    std::string finalExplosion; ///< and as it lies.
    gfx::Vec3 finalOffset{};
    std::vector<DamageEffect> damage;
    std::vector<ChunkClass> chunks;
    std::vector<ThrustEffect> thrusts;
    std::string wakeEffect;
    std::string waterEffect;

    std::vector<std::pair<gfx::Vec3, float>>
        spawns; ///< Where soldiers come out of a post that moves, from its middle, and the ways they face.
    int bleedValue = 0;

    std::string engineSound;
    std::string turnOnSound;
    std::string turnOffSound;
    std::string takeoffSound;
    std::string landSound;
    std::string deathSound;
    std::string hurtSound;
    std::string ambientSound;
    std::string collisionSound;
    std::string stepSound;
    std::string liftSound; ///< As a leg goes up.

    /** A ball it meets the ground, buildings and others with, in its own space. */
    struct Bumper {
        gfx::Vec3 place{};
        float radius = 1;
    };
    /** From its model, which loadVehicleModel reads. */
    ///@{
    Skeleton skeleton;
    std::vector<float> facing;                   ///< Which way across each bone points at rest; to the left is more.
    std::shared_ptr<const CollisionWorld> solid; ///< What it stops things with, in its own space, at rest.
    std::shared_ptr<const CollisionWorld> wreckSolid; ///< The same, of what's left of it; null for nothing.
    std::vector<CollisionShape> shapes;               ///< A walker's, by their bones, which move.
    std::vector<uint8_t> stops;                       ///< Masks of Stops, one for each of those.
    std::vector<Bumper> bumpers;
    float radius = 3; ///< About its place, round all of it,
    float height = 3;
    AnimationSet walk;
    ///@}

    bool isBuilding() const { return kind == Kind::kBuilding; }
};

/** Whether a class of the catalog's is one of these, by its kind in the program. */
bool isVehicle(const ObjectClass &type);
/** Taking what the game reads from a class's settings (docs/engines/zero/games/swbf/systems/vehicles.md). */
VehicleClass readVehicleClass(const ObjectClass &type);
/** Reads what a class's model has of it. */
void loadVehicleModel(const Catalog &catalog, VehicleClass &type);
/** The same from a model's own parts, its shapes by their bones. */
void takeVehicleModel(VehicleClass &type, Skeleton skeleton, CollisionModel model);

} // namespace reluva::zero
