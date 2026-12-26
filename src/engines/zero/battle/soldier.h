// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/classes.h"
#include "engines/zero/battle/collision_world.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::zero {

/** The least upward part of the ground's normal that legs can push off from: steeper, they only slide. */
constexpr float kFlatEnough = 0.75f;

/** What a soldier is told to do. */
struct Controls {
    float forward = 0; ///< -1 to 1.
    float strafe = 0;  ///< The same, to the right.
    float turn = 0;    ///< How far to turn since the last time, in radians, to the left.
    float look = 0;    ///< The same, up.
    bool jump = false; ///< Whether each button is down.
    bool posture = false;
    bool fire = false;
    bool fireOther = false; ///< The other hand's: grenades and the like.
    bool reload = false;
    bool zoom = false;
    bool use = false;    ///< Gets into the vehicle or gun beside them, or out.
    int changeSeat = 0;  ///< To the next free seat of their vehicle (1).
    int change = 0;      ///< To the next weapon (1) or the last (-1).
    int changeOther = 0; ///< The same, of the other hand's.
};

/** What a soldier is doing. The numbers are the program's (0x482d30). */
enum class SoldierState : uint8_t {
    kStand = 0,
    kCrouch = 1,
    kProne = 2,
    kDead = 3,
    kJump = 4,
    kThrown = 5,
    kFall = 6,
    kJet = 7,
    kLandHard = 8,
    kLandLight = 9,
    kRollRight = 10,
    kRollLeft = 11,
    // A droideka's.
    kFold = 12,
    kBall = 13,
    kUnfold = 14,
    kRide = 15, ///< In a vehicle, which moves them.
};

/** Something that happened to a soldier, for its sounds and the like. */
enum class SoldierEvent : uint8_t { kJumped, kLanded, kRolled, kCrouched, kStood, kWentProne, kJetOn, kFell };

/** Part of a soldier's body that shots hit. */
struct BodyPart {
    gfx::Vec3 low{}; ///< One end of its middle line; a ball's is as long as nothing.
    gfx::Vec3 high{};
    float radius = 0;
    bool head = false;
};

/**
 * A soldier or droideka: where they are, how they move, and their health
 * (docs/engines/zero/games/swbf/systems/soldiers.md).
 */
class Soldier {
public:
    /** The class must outlive it. */
    Soldier(const SoldierClass &type, const gfx::Vec3 &place, float yaw);

    /** Moves on, by what the world has in the way. `zoom` is how much slower it turns. */
    void update(float seconds, const Controls &controls, const Obstacles &world, float zoom = 1);
    /** Puts them in a vehicle, or keeps them with it: where they sit, and which way they aim. */
    void ride(const gfx::Mat4 &frame, const gfx::Vec3 &aim, const gfx::Vec3 &velocity);
    /** Puts them down out of one. */
    void alight(const gfx::Vec3 &place, const gfx::Vec3 &velocity);
    /** Takes health away. @return Whether that was the end of them. */
    bool hurt(float amount);
    /** Gives some back, to the class's most. */
    void heal(float amount);
    /** Pushes them off their feet; `chance`, 0 to 1 at random, has a part in how they land. */
    void throwAt(const gfx::Vec3 &velocity, float chance);

    const SoldierClass &type() const { return *_type; }
    const gfx::Vec3 &place() const { return _place; } ///< Of their feet.
    const gfx::Vec3 &velocity() const { return _velocity; }
    const gfx::Vec3 &groundNormal() const { return _normal; }
    float yaw() const { return _yaw; }     ///< Facing (sin, 0, cos) of it.
    float pitch() const { return _pitch; } ///< Up.
    Posture posture() const;
    SoldierState state() const { return _state; }
    float stateTime() const { return _stateTime; } ///< Seconds in it.
    bool onGround() const { return _onGround; }
    bool alive() const { return _state != SoldierState::kDead; }
    float health() const { return _health; }
    float jetFuel() const { return _jetFuel; } ///< 0 to 1.
    /** Which way they were hit or thrown from, by the body: 0 front, 1 back, 2 left, 3 right. */
    int fellTowards() const { return _fell; }
    void setFell(int way) { _fell = way; }
    /** Whether their hands are free to use what they hold. */
    bool canFire() const;
    /** How tall they are now. */
    float height() const;
    /** From the model's space to the world's. */
    gfx::Mat4 frame() const;
    /** Which way they aim, as an axis. */
    gfx::Vec3 aim() const;
    /** Where their eyes are. */
    gfx::Vec3 eye() const;
    /** What of them can be hit now. */
    std::vector<BodyPart> body() const;
    /** What happened since the last time this was asked. */
    std::vector<SoldierEvent> takeEvents();

private:
    void step(float seconds, const Controls &controls, const Obstacles &world);
    void enter(SoldierState state);
    void changeState(float seconds, const Controls &controls, const Obstacles &world);
    void changeOnGround(const Controls &controls, const Obstacles &world);
    void changeInAir(const Controls &controls);
    void getUp(const Obstacles &world);
    void takePosture(const Controls &controls, const Obstacles &world);
    void changeDroideka(const Controls &controls);
    void jump(const Controls &controls);
    void startJet(const Controls &controls);
    void flyJet(float seconds, const Controls &controls);
    void walk(float seconds, const Controls &controls);
    void rollBall(float seconds, const Controls &controls);
    void meetWorld(const Obstacles &world);
    void pushOut(const std::vector<Contact> &contacts, bool upper);
    void keepToGround(const Obstacles &world);
    bool hasRoom(float height, const Obstacles &world) const;
    bool isAirborne() const;

    const SoldierClass *_type;
    gfx::Vec3 _place;
    gfx::Vec3 _velocity{};
    gfx::Vec3 _normal{0, 1, 0}; // of the ground
    float _yaw;
    float _pitch = 0;
    gfx::Mat4 _seat{}; // where they sit, as they ride
    SoldierState _state = SoldierState::kStand;
    SoldierState _before = SoldierState::kStand; // a roll
    float _stateTime = 0;
    float _airTime = 0;
    bool _onGround = true;
    float _landed = 0; // how fast it came down, this step
    bool _jumpWas = false;
    bool _jumpPressed = false;
    bool _postureWas = false;
    float _postureTime = 0;
    bool _postureUsed = false; // the button did its work since it went down
    float _health;
    float _jetFuel = 1;
    float _chance = 0; // how a throw ends
    int _fell = 0;
    std::vector<SoldierEvent> _events;
};

} // namespace reluva::zero
