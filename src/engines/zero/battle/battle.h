// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/classes.h"
#include "engines/zero/battle/collision_world.h"
#include "engines/zero/battle/mission.h"
#include "engines/zero/battle/soldier.h"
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
    int team = 0;
    int target = -1; ///< Whom it follows.
    float age = 0;
    float health = 0;
    float strength = 1;
    int bounces = 0;
    bool resting = false;
    int stuckTo = -1; ///< A fighter; it moves with them.
    gfx::Vec3 stuckAt{};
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
    };

    Kind kind;
    int fighter = -1;
    int by = -1; ///< Who did it.
    gfx::Vec3 place{};
    gfx::Vec3 to{};
    gfx::Vec3 normal{0, 1, 0};
    SoldierEvent soldier = SoldierEvent::kJumped;
    WeaponEvent weaponEvent = WeaponEvent::kShot;
    ImpactOn on = ImpactOn::kStatic;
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
    /** Everything given must outlive it. */
    Battle(ClassBook &book, const CollisionWorld &world, uint32_t seed);

    /** How high the water is; without any, nothing splashes. */
    void setWater(std::optional<float> height) { _water = height; }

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
    /** What happened since the last time this was asked. */
    std::vector<BattleEvent> takeEvents();

    /** Sets an explosion off. `by` did it; -1 for nobody. */
    void explode(const ExplosionClass &type, const gfx::Vec3 &place, const gfx::Vec3 &normal, int by);
    /** Hurts a fighter: their shield first. @return Whether they died of it. */
    bool hurt(Fighter &whom, float amount, const std::array<float, kHealthTypes> &scales, float shieldScale, int by,
              const gfx::Vec3 &way);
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
        bool shield = false;
        ImpactOn on = ImpactOn::kStatic;
    };

    std::optional<Met> meet(const gfx::Vec3 &from, const gfx::Vec3 &to, int owner, bool water) const;
    void updateFighter(Fighter &fighter, float seconds);
    void changeWeapons(Fighter &fighter) const;
    void lockOn(Fighter &fighter, float seconds) const;
    void release(Fighter &fighter, Fighter::Carried &carried, const Release &what);
    void launch(Fighter &fighter, const Release &what, const OrdnanceClass &type, const gfx::Vec3 &way);
    void strike(Fighter &fighter, const WeaponClass &type);
    void repair(const Fighter &fighter, const Release &what);
    void lightning(Fighter &fighter, const Release &what, const OrdnanceClass &type, const gfx::Vec3 &way);
    void keepWithin(const Fighter &fighter, const WeaponClass &weapon, const OrdnanceClass &type);

    void updateShot(Shot &shot, float seconds);
    void updateLying(Shot &shot, float seconds);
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
    std::array<std::array<Relation, kTeams>, kTeams> _relations{};
    std::vector<std::unique_ptr<Fighter>> _fighters;
    std::vector<Shot> _shots;
    std::vector<BattleEvent> _events;
    int _nextFighter = 0;
    int _nextShot = 0;
};

} // namespace reluva::zero
