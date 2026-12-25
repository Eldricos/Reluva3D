// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/soldier.h"
#include "engines/zero/battle/vehicle_class.h"
#include "engines/zero/battle/weapon.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::zero {

/** What a vehicle did, or what happened to it. */
enum class VehicleEvent : uint8_t {
    kTakeOff,
    kLand,
    kCrash, ///< Hit something hard enough to hurt.
    kStep,  ///< A walker put a foot down,
    kLift,  ///< or takes one up.
    kAct,   ///< A trap or a machine was set off,
    kTrap,  ///< and a trap hit what's below.
};

/** What's between a flyer and the ground. */
enum class Flight : uint8_t { kLanded, kTakingOff, kFlying, kLanding };

/** A weapon of a seat's, and which way its parts point. */
struct Gun {
    /** An aimer's turn from where it rests; down and to the left are more. */
    struct Aim {
        float pitch = 0;
        float yaw = 0;
        std::vector<float> recoil; ///< Of each of its barrels, in metres.
    };

    const MountedWeapon *type;
    Weapon weapon;
    std::vector<Aim> aims;
    int next = 0; ///< Which of all its barrels shoots next.
};

/** One of a vehicle's seats, and who's in it. */
struct Seat {
    const SeatClass *type;
    int rider = -1; ///< A fighter; -1 for nobody.
    /** Which way they look, from the vehicle's own way; down and to the left are more. */
    float pitch = 0;
    float yaw = 0;
    std::vector<Gun> guns;
    std::array<int, 2> held{-1, -1}; ///< Which of those each trigger is for.
};

/**
 * A vehicle or a fixed gun: how it moves, which way its parts turn, and
 * who's in it (docs/engines/zero/games/swbf/systems/vehicles.md).
 */
class Vehicle {
public:
    /** Everything given must outlive it, and the weapons' classes. */
    Vehicle(int id, const VehicleClass &type, ClassBook &book, const gfx::Mat4 &place);

    /**
     * Goes on by `seconds`, at most a thirtieth.
     * @param controls Its driver's; null without one.
     */
    void update(float seconds, const Controls *controls, const Obstacles &world, std::optional<float> water);
    /** Turns a seat's view by its rider's controls, and its guns to `at`. */
    void aim(Seat &seat, float seconds, const Controls &controls, const gfx::Vec3 &at);

    int id() const { return _id; }
    const VehicleClass &type() const { return *_type; }
    const gfx::Vec3 &place() const { return _place; }
    const gfx::Vec3 &velocity() const { return _velocity; }
    float yaw() const { return _yaw; }
    /** From its own space to the world's. */
    const gfx::Mat4 &frame() const { return _frame; }
    /** Its bones, in its own space, as they are now. */
    const std::vector<gfx::Mat4> &pose() const { return _pose; }
    gfx::Vec3 middle() const;
    Flight flight() const { return _flight; }
    /** How hard its engine works, 0 to 1. */
    float thrust() const { return _thrust; }

    const WeaponClass *dome = nullptr; ///< The shield round it, while that's on.
    int team = 0;                      ///< Its riders', or of who may take it.
    std::vector<Seat> &seats() { return _seats; }
    const std::vector<Seat> &seats() const { return _seats; }
    /** Whether anybody's in it. */
    bool isEmpty() const;
    /** Whoever's in the first seat; -1 for nobody. */
    int driver() const { return _seats.empty() ? -1 : _seats.front().rider; }
    /** Keeps a flyer in the air between these heights of the map. */
    void keepBetween(float seconds, float lowest, float highest);
    /** The first seat that's free; -1 without one. */
    int freeSeat() const;
    /** The one a fighter is in; -1 for none. */
    int seatOf(int fighter) const;

    /** Where a seat's rider sits: from their own space to the world's. */
    gfx::Mat4 seatFrame(const Seat &seat) const;
    /** Which way a seat's rider looks, and its left and up, from the world's zero. */
    gfx::Mat4 viewOf(const Seat &seat) const;
    /** What a point given from the seat's middle is in the world, turned with the view across. */
    gfx::Vec3 fromSeat(const Seat &seat, const gfx::Vec3 &offset) const;
    gfx::Vec3 eyeOf(const Seat &seat) const { return fromSeat(seat, seat.type->eye); }
    /** Where the next shot of a gun comes from, and which way it goes to hit `at`. */
    struct Muzzle {
        gfx::Vec3 place{};
        gfx::Vec3 way{0, 0, 1};
    };
    Muzzle muzzleOf(const Seat &seat, const Gun &gun, const gfx::Vec3 &at) const;
    /** Goes on to the next barrel, this one jumping back. */
    static void shot(Gun &gun);

    float health() const { return _health; }
    bool alive() const { return _health > 0; }
    /** Takes health away. @return Whether that broke it. */
    bool hurt(float amount);
    void heal(float amount);
    /** Mends a broken building. @return Whether it's whole again. */
    bool rebuild(float amount);
    /** Seconds since it broke. */
    float deadTime() const { return _deadTime; }
    /** Makes it whole again. */
    void restore();
    /** Pushes it, as an explosion does. */
    void push(const gfx::Vec3 &velocity);
    /** Sets a trap or a machine off. @return Whether it wasn't already. */
    bool act();
    /** Where a node of its model is now; its place without it. */
    gfx::Vec3 nodeAt(const std::string &node) const;
    /** Puts it in the air, coming down to land. */
    void comeDown(float height);

    /** Whether it's still there: not once it has blown up, but for a wreck. */
    bool isSolid() const { return !isSprung() && (alive() || isDying() || _type->wreckSolid != nullptr); }
    /** Whether it's a trap that has been set off. */
    bool isSprung() const { return _type->motion && _type->motion->isTrap && (_acting || !alive()); }
    /** Whether it's falling over, or down, before it blows up. */
    bool isDying() const { return _dying; }
    /** The same as Obstacles', of only this. */
    ///@{
    std::optional<RayHit> ray(const gfx::Vec3 &from, const gfx::Vec3 &to, Stops what) const;
    std::vector<Contact> ball(const gfx::Vec3 &centre, float radius, Stops what) const;
    ///@}

    /** What it did since the last time this was asked. */
    std::vector<VehicleEvent> takeEvents();
    /** What crashing took of its health since then. */
    float takeCrash();

private:
    void drive(float seconds, const Controls &controls, const Obstacles &world, std::optional<float> water);
    void spring(float seconds, const Obstacles &world, std::optional<float> water);
    void lift(float seconds, const Obstacles &world, std::optional<float> water);
    void fly(float seconds, const Controls &controls, const Obstacles &world, std::optional<float> water);
    void stride(float seconds, const Controls &controls, const Obstacles &world);
    void nextStep(bool walking, float turn);
    void move(float seconds);
    void play(const std::string &animation);
    void bump(const Obstacles &world, bool ground);
    void lookTo(Seat &seat, float seconds, const Controls &controls) const;
    float heightOver(const Obstacles &world, std::optional<float> water, float reach) const;
    void setFrame();
    void setPose();
    const CollisionWorld *solid() const;
    std::shared_ptr<const CollisionWorld> movedShapes() const;
    float restOf(const std::string &node) const;
    float acrossOf(const Seat &seat) const;
    gfx::Vec3 pointingOf(int bone) const;

    int _id;
    const VehicleClass *_type;
    std::vector<Seat> _seats;
    gfx::Vec3 _place{};
    gfx::Vec3 _velocity{};
    float _yaw = 0;
    float _pitch = 0; // up is more
    float _roll = 0;  // to the left is more
    float _yawRate = 0;
    float _pitchRate = 0;
    float _rollRate = 0;
    float _leanPitch = 0; // only for show
    float _leanRoll = 0;
    gfx::Mat4 _rest{}; // a building's place, which may be turned any way
    gfx::Mat4 _frame{};
    gfx::Vec3 _middle{};
    std::vector<gfx::Mat4> _pose;
    std::vector<gfx::Mat4> _spin;                         // how far each bone's space is turned from the model's
    mutable std::shared_ptr<const CollisionWorld> _moved; // a walker's, as it stands now, once asked for
    float _health;
    float _deadTime = 0;
    float _rebuilt = 0;
    bool _dying = false;
    float _thrust = 0;
    float _grounded = 0;
    float _crash = 0;
    float _waterTime = 0;

    Flight _flight = Flight::kLanded;
    float _share = 0; // of the way from landed to flying
    float _speed = 0;
    float _strafe = 0;
    bool _jumpWas = false;

    const Animation *_step = nullptr;
    float _stepAt = 0; // frames into it
    float _pause = 0;  // before it moves again by itself
    bool _acting = false;
    enum class Stance : uint8_t { kIdle, kLeft, kRight } _stance = Stance::kIdle;
    std::vector<VehicleEvent> _events;
};

} // namespace reluva::zero
