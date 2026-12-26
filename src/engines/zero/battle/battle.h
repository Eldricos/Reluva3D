// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/classes.h"
#include "engines/zero/battle/collision_world.h"
#include "engines/zero/battle/mission.h"
#include "engines/zero/battle/soldier.h"
#include "engines/zero/battle/vehicle.h"
#include "engines/zero/battle/weapon.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace reluva::zero {

/** A soldier in a battle, with what they carry. */
struct Fighter {
    /** One weapon they carry. */
    struct Carried {
        Weapon weapon;
        int channel = 0; ///< 0: the main trigger's, 1: the other's.
    };

    int id = 0;
    int team = 0;
    bool player = false; ///< Whether a person plays them.
    Soldier body;
    std::vector<Carried> weapons;
    std::array<int, 2> held{-1, -1}; ///< Which weapon each trigger is for; -1 without any.
    Controls controls;               ///< For the next update.
    /** Where their camera is, which they aim by; without it, by their eyes. */
    std::optional<gfx::Vec3> aimFrom;
    /** Whom their launcher is locked on, and for how long it's been. */
    int target = -1;
    float targetTime = 0;

    int vehicle = -1; ///< What they're in; -1 for nothing.
    int seat = 0;     ///< And which of its seats.
    bool useWas = false;

    /** The weapon they show in their hands; null without one. */
    const Weapon *shown() const;
    /** What they aim with is zoomed by. */
    float zoom() const;
    /** The shield around them, whether it's on or not; null without one. */
    const Weapon *shield() const;
};

/** Something shot, thrown or dropped. */
struct Shot {
    int id = 0;
    const OrdnanceClass *type = nullptr;
    gfx::Vec3 place{};
    gfx::Vec3 velocity{};
    gfx::Vec3 up{0, 1, 0}; ///< What it lies on.
    int owner = -1;
    int from = -1; ///< The vehicle it was shot from, which it doesn't hit; -1 for none.
    int team = 0;
    int target = -1; ///< Whom or what it follows.
    float age = 0;
    float health = 0;
    float strength = 1;
    int bounces = 0;
    bool resting = false;
    int stuckTo = -1; ///< A fighter or a vehicle; it moves with them.
    gfx::Vec3 stuckAt{};
    const WeaponClass *weapon = nullptr; ///< What shot it.
    std::vector<gfx::Vec3> coils;        ///< Where a cable holds on, in the walker's space, the first one first.
    bool gone = false;
};

/** Something that happened in a battle, to be seen or heard. */
struct BattleEvent {
    enum class Kind : uint8_t {
        kSoldier, ///< `soldier` happened to `fighter`.
        kWeapon,  ///< `weaponEvent` happened to `weapon`, theirs.
        kImpact,  ///< `ordnance` hit something, `on`.
        kExpire,  ///< It ended in the air.
        kBounce,
        kExplosion, ///< `explosion` went off.
        kLightning, ///< `ordnance` struck from `place` to `to`.
        kHurt,      ///< `fighter` lost `amount`.
        kDeath,
        kPickup, ///< `fighter` took `ordnance`.
        kStrike, ///< A blade hit `fighter`, or something else at `place`.
        kEnter,  ///< `fighter` got into `vehicle`, or changed seats.
        kLeave,
        kVehicle,       ///< `vehicleEvent` happened to `vehicle`.
        kVehicleHurt,   ///< `vehicle` lost `amount`.
        kVehicleBroken, ///< It lost the last of its health,
        kVehicleGone,   ///< and blew up.
        kVehicleBack,   ///< A building stands again.
        kRecharge,      ///< The recharge droid `vehicle` gave something.
    };

    Kind kind;
    int fighter = -1;
    int by = -1; ///< Who did it.
    int vehicle = -1;
    VehicleEvent vehicleEvent = VehicleEvent::kCrash;
    gfx::Vec3 place{};
    gfx::Vec3 to{};
    gfx::Vec3 normal{0, 1, 0};
    SoldierEvent soldier = SoldierEvent::kJumped;
    WeaponEvent weaponEvent = WeaponEvent::kShot;
    ImpactOn on = ImpactOn::kStatic;
    bool head = false; ///< Whether `ordnance` hit `fighter` there.
    const WeaponClass *weapon = nullptr;
    const OrdnanceClass *ordnance = nullptr;
    const ExplosionClass *explosion = nullptr;
    float amount = 0;
};

/**
 * Soldiers on a map, and what they shoot, throw and drop at each other
 * (docs/engines/zero/games/swbf/systems/weapons.md). The same controls
 * from the same start always give the same battle.
 */
class Battle {
public:
    /** The map and the vehicles on it but for one, for what moves among them. The battle must outlive it. */
    class Surroundings : public Obstacles {
    public:
        Surroundings(const Battle &battle, int but) : _battle(battle), _but(but) {}
        std::optional<RayHit> ray(const gfx::Vec3 &from, const gfx::Vec3 &to, Stops what) const override {
            return _battle.ray(from, to, what, _but);
        }
        std::vector<Contact> ball(const gfx::Vec3 &centre, float radius, Stops what) const override;

    private:
        const Battle &_battle;
        int _but;
    };

    /** A fighter or a vehicle, as something to shoot at. */
    struct Target {
        int id = -1;
        int team = 0;
        gfx::Vec3 place{};
        gfx::Vec3 middle{};
        gfx::Vec3 velocity{};
        HealthType type = HealthType::kPerson;
        float width = 0.6f; ///< Half of it.
        bool vehicle = false;
    };

    /** Everything given must outlive it. */
    Battle(ClassBook &book, const CollisionWorld &world, uint32_t seed);

    /** How high the water is; without any, nothing splashes. */
    void setWater(std::optional<float> height) { _water = height; }
    std::optional<float> water() const { return _water; }
    /** Between which heights flyers stay, and up to which one a player's does. */
    void setFlyHeights(float lowest, float highest, float highestForPlayers) {
        _flyHeights = {lowest, highest, highestForPlayers};
    }

    /** How much of the harm friends do each other counts, 0 to 1; what one does to oneself always does. */
    void setFriendlyFire(float share) { _friendlyFire = share; }

    /** How a team takes another; at first each is every other's enemy. */
    ///@{
    void setRelation(int team, int other, Relation relation);
    Relation relation(int team, int other) const;
    bool areEnemies(int team, int other) const { return relation(team, other) == Relation::kEnemy; }
    bool areFriends(int team, int other) const { return relation(team, other) == Relation::kFriend; }
    ///@}

    /** Puts a soldier on the map. @return Their number, or -1 where there's no such class. */
    int spawn(const std::string &type, size_t file, int team, const gfx::Vec3 &place, float yaw);
    void remove(int fighter);
    /** Goes on by `seconds`. */
    void update(float seconds);

    Fighter *fighter(int id);
    const Fighter *fighter(int id) const;
    const std::vector<std::unique_ptr<Fighter>> &fighters() const { return _fighters; }
    const std::vector<Shot> &shots() const { return _shots; }
    /**
     * Puts a vehicle or a fixed gun on the map, for a team's soldiers, or 0 for anyone's.
     * @return Its number, which no soldier has too, or -1 where there's no such class.
     */
    int addVehicle(const std::string &type, size_t file, int team, const gfx::Mat4 &place);
    void removeVehicle(int vehicle);
    Vehicle *vehicle(int id);
    const Vehicle *vehicle(int id) const;
    const std::vector<std::unique_ptr<Vehicle>> &vehicles() const { return _vehicles; }
    /** A recharge droid gives those around it what it has for them (0x4fad30). */
    void recharge(Vehicle &station);
    /** Puts something to pick up on the map, for as long as nobody takes it. */
    void drop(const std::string &type, size_t file, const gfx::Vec3 &place);
    /** Whether a fighter may take a seat of it. */
    bool mayEnter(const Fighter &fighter, const Vehicle &vehicle) const;
    /** The vehicle with a free seat within a fighter's reach; -1 without one. */
    int vehicleBeside(const Fighter &fighter) const;
    /** Puts a fighter in one's first free seat. @return Whether they got in. */
    bool enter(Fighter &fighter, int vehicle);
    void leave(Fighter &fighter);
    /** What a fighter's in; null for those on foot. */
    ///@{
    const Vehicle *vehicleOf(const Fighter &fighter) const;
    const Seat *seatOf(const Fighter &fighter) const;
    ///@}
    /** What stops things here: the map, and the vehicles on it but for one. */
    std::optional<RayHit> ray(const gfx::Vec3 &from, const gfx::Vec3 &to, Stops what, int but = -1) const;
    /** Whether nothing's in the way of a shot from `from` to a fighter's or vehicle's middle. */
    bool canReach(const gfx::Vec3 &from, int target, int but = -1) const;
    /** One that's there, alive and can be shot at. */
    std::optional<Target> target(int id) const;
    /** The middle of a fighter or a vehicle that's there and alive. */
    std::optional<gfx::Vec3> middleOf(int target) const;

    /** What happened since the last time this was asked. */
    std::vector<BattleEvent> takeEvents();

    /** Sets an explosion off. `by` did it; -1 for nobody. */
    void explode(const ExplosionClass &type, const gfx::Vec3 &place, const gfx::Vec3 &normal, int by);
    /** Hurts a fighter: their shield first. @return Whether they died of it. */
    bool hurt(Fighter &whom, float amount, const std::array<float, kHealthTypes> &scales, float shieldScale, int by,
              const gfx::Vec3 &way);
    /** Hurts a vehicle. @return Whether that broke it. */
    bool hurtVehicle(Vehicle &what, float amount, const std::array<float, kHealthTypes> &scales, int by);
    /** The weapon a fighter shoots with: their seat's in a vehicle, or their own. */
    const Weapon *heldBy(const Fighter &fighter) const;
    /** What a weapon shoots; null for nothing. */
    const OrdnanceClass *ordnanceOf(const WeaponClass &weapon) const {
        return _book.ordnance(weapon.ordnance, weapon.file);
    }
    /** Where a fighter looks from: their own eyes, or their seat's. */
    gfx::Vec3 eyeOf(const Fighter &fighter) const;
    /** Where a fighter's shots come from. */
    gfx::Vec3 muzzleOf(const Fighter &fighter) const;
    /** What a fighter aims at. */
    gfx::Vec3 aimedAt(const Fighter &fighter) const;

private:
    /** What a moving thing met first. */
    struct Met {
        float fraction = 1;
        gfx::Vec3 point{};
        gfx::Vec3 normal{0, 1, 0};
        Fighter *fighter = nullptr;
        Vehicle *vehicle = nullptr;
        bool shield = false;
        bool head = false;
        ImpactOn on = ImpactOn::kStatic;
    };

    /** Which way a shot goes, from where, and what it has of its shooter's speed. */
    struct Source {
        Fighter &fighter;
        gfx::Vec3 place{};
        gfx::Vec3 way{};
        gfx::Vec3 velocity{};
    };
    // What a shot by `owner`, from the vehicle `but`, meets.
    std::optional<Met> meet(const gfx::Vec3 &from, const gfx::Vec3 &to, int owner, int but, bool water) const;
    void updateVehicle(Vehicle &vehicle, float seconds);
    void updateRider(Fighter &fighter, float seconds);
    void useSeat(Fighter &fighter);
    void crash(Vehicle &vehicle);
    void runOver(Vehicle &vehicle);
    void blowUp(Vehicle &vehicle);
    void rebuild(Vehicle &vehicle, float amount);
    void crush(Vehicle &trap);
    bool hasCable(int vehicle) const;
    void updateDome(Vehicle &vehicle) const;
    void tellWeapon(const Fighter &fighter, Weapon &weapon, const gfx::Vec3 &place);
    void updateFighter(Fighter &fighter, float seconds);
    void changeWeapons(Fighter &fighter) const;
    void lockOn(Fighter &fighter, float seconds) const;
    void release(const Source &source, const Weapon &weapon, const Release &what);
    void launch(const Source &source, const Release &what, const OrdnanceClass &type, const gfx::Vec3 &way);
    void strike(Fighter &fighter, const WeaponClass &type);
    void repair(const Fighter &fighter, const Release &what);
    void lightning(const Source &source, const Release &what, const OrdnanceClass &type, const gfx::Vec3 &way);
    void keepWithin(const Fighter &fighter, const WeaponClass &weapon, const OrdnanceClass &type);

    void updateShot(Shot &shot, float seconds);
    void updateLying(Shot &shot, float seconds);
    void updateCable(Shot &shot, float seconds);
    void wind(Shot &cable, Vehicle &walker, const gfx::Vec3 &tail);
    void steer(Shot &shot, float seconds) const;
    void fly(Shot &shot, float seconds);
    void bounce(Shot &shot, const Met &met);
    void hit(Shot &shot, const Met &met);
    void hitLying(const gfx::Vec3 &from, const gfx::Vec3 &to, float amount);
    void end(Shot &shot, const std::string &explosion, const gfx::Vec3 &normal);
    void expire(Shot &shot);

    BattleEvent &tell(BattleEvent::Kind kind, const gfx::Vec3 &place);
    void shove(Fighter &whom, const gfx::Vec3 &push);

    ClassBook &_book;
    const CollisionWorld &_world;
    std::mt19937 _random;
    std::optional<float> _water;
    std::array<float, 3> _flyHeights{-1e6f, 1e6f, 1e6f}; // the lowest, the highest, and that for players
    float _friendlyFire = 1;
    std::array<std::array<Relation, kTeams>, kTeams> _relations{};
    std::vector<std::unique_ptr<Fighter>> _fighters;
    std::vector<std::unique_ptr<Vehicle>> _vehicles;
    std::vector<Shot> _shots;
    std::vector<BattleEvent> _events;
    int _next = 0; // a fighter's or a vehicle's number
    int _nextShot = 0;
};

} // namespace reluva::zero
