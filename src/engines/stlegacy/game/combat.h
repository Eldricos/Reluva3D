// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Weapons and damage in the native game: a craft's systems from its
// definition (0x4c8f00, 0x490ad0, 0x48f580, 0x488b50), a hit on it as the
// program takes one (Craft's +0xd4, 0x4aaf40) through its shields
// (0x48fa20) to its hull and systems (0x4a5740, 0x490380), the shields'
// recharge and the systems' repair each cycle (0x48f980, 0x4aa5c0), death
// and the explosion's time before the craft is removed (0x4ae260,
// 0x4a9400, 0x4a97b0); the program's own random numbers (0x62eaf0), and
// the weapons' definitions fired by Reluva's own rules. See
// docs/engines/stlegacy/systems/combat.md.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::stlegacy {

class GameFiles;
struct OdfObject;

/**
 * The settings damage goes by, from config.cfg and myconfig.cfg as LConfig
 * makes their numbers (configNumber); each starts as the program
 * registers it, at the address given.
 */
struct CombatSettings {
    float baseHullHitPoints = 500;                    // cfg_baseHullHitPoints (0x7380e0)
    float baseHullHitPointsWeight = 1;                // 0x7380e4
    float percentOfHullHPs = 0.13f;                   // cfg_percentOfHullHPs (0x737a58): the other systems' health
    float baseShieldHitPoints = 500;                  // 0x737fb8
    float baseShieldHitPointsWeight = 1;              // 0x737fbc
    float baseShieldRechargeRate = 50;                // 0x737fb0
    float weaponRateBoost = 1;                        // weaponRateBoost (0x752768), a console variable
    float baseShieldRechargeRateWeight = 1;           // 0x737fb4
    float minShieldFractionWeight = 0.3f;             // 0x737fc0
    float shieldUnderAttackRechargeModifier = 0.75f;  // 0x737fc8
    float shieldsAbsorb = 1;                          // 0x737fcc
    float shieldBleedBasePercent = 0.05f;             // 0x737fd0
    float shieldBleedHullDamagePercent = 0.333f;      // 0x737fd4
    float shieldEnergyDamageBonusModifier = 0.25f;    // 0x737fd8
    float shieldEnergyDamagePenaltyModifier = 0.5f;   // 0x737fdc
    float timeShieldsDown = 2;                        // g_timeShieldsDown (0x737fe0): shieldDisableTime unless given
    float shieldsOnlineThreshold = 0.3f;              // 0x737fe4
    float shieldRechargeEnergyWeight = 1;             // 0x737fe8
    float subsystemTargetingHullBleedModifier = 1;    // 0x737fec
    float systemDisabledThreshold = 0.2f;             // 0x7380d0
    float systemEnableThreshold = 0.3f;               // 0x7380d4
    float minSystemPerformance = 0.5f;                // 0x7380dc
    float photonShieldDamageModifier = 1;             // 0x739620
    float phaserHullDamageModifier = 1;               // 0x739624
    float photonHullDamageModifier = 1;               // 0x739628
    float polarizedHullPlatingDamageReduction = 0.5f; // 0x73962c
    float damageAppliedToHull = 1;                    // cfg_DAMAGE_APPLIED_TO_HULL (0x73964c)
    float damageAppliedToSystem = 0.5f;               // 0x739650
    float randomSystemDamageFrequency = 0.5f;         // 0x739654
    float spPlayerDamageModifier = 1;                 // 0x7395fc
    float spAIDamageModifier = 1;                     // 0x739600
    float retryMissionDifficultyCap = 0.25f;          // 0x739614
    float retryMissionDifficultyIncrement = 0.05f;    // 0x739618
    float easyDamage = 0.5f;                          // cfg_EASY_DAMAGE (0x7395f4)
    float hardDamage = 2;                             // cfg_HARD_DAMAGE (0x7395f8)
    float phaserDamageMultiplier = 2;                 // 0x74a384
    float phaserIntensityDamageModifier = 1;          // 0x74a370
    /** The weapons system's energy (+0x8c): what beams drain of it a second, by the definition's rate (0x493b05). */
    float weaponsDiminish = 0.5f; // g_weaponsDiminish (0x73851c)
    /** What the energy must be over for the AI's beams (0x493ebe), and for any craft's (0x493ed5, 0x493efb). */
    ///@{
    float aiEnergyThreshold = 0.75f;           // g_AiEnergyThreshold (0x738538)
    float minWeaponEnergyToFirePhasers = 0.2f; // 0x738534
    ///@}
    /**
     * cfg_weaponDamageWeight: how far the weapons system's level weighs a
     * weapon's damage, as cfg_weaponRangeWeight weighs its reach; where the
     * program reads it isn't found, nor its own value (1 here).
     */
    float weaponDamageWeight = 1;
    /** A beam's damage by how far its target is: its distance squared over its range squared (0x5e0c86). */
    ///@{
    float damageDistanceFull = 1;         // 0x74a374: under a quarter
    float damageDistance3quarter = 0.75f; // 0x74a378: under a half
    float damageDistanceHalf = 0.5f;      // 0x74a37c: under three quarters
    float damageDistanceQuarter = 0.25f;  // 0x74a380: beyond
    ///@}
};

/** config.cfg's, then myconfig.cfg's, over the program's own. */
CombatSettings readCombatSettings(const GameFiles &files);

/**
 * The program's random numbers (0x62eaf0, the generator at [0x7d2704]): a
 * state that each draw takes to (state * 0x8e1 + 0x1f) mod 2^32 mod
 * 0x19981595, the draw being the new state mod its range.
 */
class ProgramRandom {
public:
    explicit ProgramRandom(uint32_t state = 1) : _state(state) {}
    /** 0 to `n` - 1; 0, the state as it was, for `n` 0 (0x62eafa). */
    uint32_t below(uint32_t n);
    /** 0 to `scale`, in 100,001 steps (0x62ec20): below(100001) times `scale` times 1e-5. */
    float real(float scale);
    uint32_t state() const { return _state; }

private:
    uint32_t _state;
};

/**
 * One of a craft's systems (ShipSystem): its health, out of a most it
 * has from its level, and whether it is disabled (+0x20), as damage
 * leaves it at or below cfg_systemDisabledThreshold of its most.
 */
struct ShipSystem {
    bool present = false;
    float max = 0;     // +8
    float current = 0; // +0x10
    bool disabled = false;

    /**
     * How well it works (vfunc +0x10, 0x490140): its health's fraction, at
     * least cfg_minSystemPerformance; 0.01 while disabled.
     */
    float performance(const CombatSettings &s) const;
    /**
     * Damage taken (0x490380): its health less `amount`, disabled at or
     * below the threshold; gone at 0 (vfunc +0x28).
     * @return What was beyond its health, which passes on: all of `amount` once it is at 0.
     */
    float damage(float amount, const CombatSettings &s);
    /**
     * Mended (0x490180), to its most, enabled again at
     * cfg_systemEnableThreshold. @return What was beyond its most.
     */
    float repair(float amount, const CombatSettings &s);
    /** What it lacks of its most (0x4a6930): nothing once at 0, which repair doesn't bring back. */
    float missing() const;
};

/** A craft's shields (ShieldSystem): a system, and its hit points over it. */
struct Shields {
    ShipSystem system;
    int32_t level = 0;          // shieldsLevel, +4
    float hitPoints = 0;        // +0x40
    float maxHitPoints = 0;     // +0x44
    bool down = false;          // +0x3c: until recharged to cfg_shieldsOnlineThreshold of the most
    float rate = 0;             // +0x34, the recharge's last, a second
    float rechargeModifier = 1; // the definition's shieldRechargeRateModifier (class +0x44)
    float disableTime = 2;      // shieldDisableTime (class +0x50): how far under 0 they go down
};

/** What kind of weapon a definition is, by its `weaponType` and `classLabel`. */
enum class WeaponKind {
    kPhaser, // a beam (Phaser, 0x5e0670): its damage grows the longer it holds
    kPulse,  // a pulse phaser's shot (PulsePhaser, 0x5e2c70): less the further it goes
    kPhoton, // a torpedo (PhotonTorpedo, launched, 0x492550)
};

/** A weapon of a craft's: its definition (`weapon1` and on) as WeaponClass reads it (0x63aadf to 0x63b1ef). */
struct WeaponDefinition {
    std::string odf;
    WeaponKind kind = WeaponKind::kPhaser;
    float fireArc = 40;     // degrees, the whole arc (+0x338)
    float range = 0;        // +0x344
    float shotDelay = 0;    // seconds between shots (+0x3d4)
    float weaponDamage = 3; // +0x340
    float hitChance = 1;    // +0x348
    float shotSpeed = 0;    // a torpedo's (0x5e70f0)
    float lifeSpan = 0;     // a shot's or a beam's seconds
    /** weaponType `special` (+0x31c 2, 0x63afdd), as a tractor beam's: not fired by Reluva. */
    bool special = false;
    /**
     * One of the craft's hardpoints it fires from (weaponHardpoints<n>,
     * 0x637238): its node in the craft's model, where it is and the way
     * its z axis points, at the model's scale in the craft's own axes.
     */
    struct Hardpoint {
        std::string name;
        /** Half the arc, in radians: the name's own after a comma, else fireArc's (0x637275). */
        float halfArc = 0;
        std::array<float, 3> at = {0, 0, 0};
        std::array<float, 3> axis = {0, 0, 1};
    };
    /** Those found in the model; the names alone until the world places them. */
    std::vector<Hardpoint> hardpoints;
    /** Whether they were looked for in a model: else its craft's centre and forward stand for them. */
    bool placed = false;
};

/** What a craft's definition says of its systems and how it takes damage. */
struct CombatDefinition {
    /** `hasHull` and the like (0x4c8f74 to 0x4c90ef), false unless given. */
    ///@{
    bool hasHull = false;
    bool hasShields = false;
    bool hasEngines = false;
    bool hasSensors = false;
    bool hasWeapons = false;
    ///@}
    int32_t hullLevel = 1000;    // hullLevel (0x490b03)
    int32_t shieldsLevel = 1000; // shieldsLevel (0x48f616)
    float shieldRechargeRateModifier = 1;
    float shieldDisableTime = -1;        // given, else cfg's timeShieldsDown
    bool hullPlating = false;            // hasHullPlating (+0x25c)
    bool randomSystemDamage = true;      // receivesRandomSystemDamage (+0x250)
    float photonHullDamageReduction = 1; // +0x254
    float repairRate = 0;                // repairRate (+0x320): health a second
    bool starbase = false;               // is_starbase (+0x279): left out of the teams' strengths
    bool cloak = false;                  // a weapon of classLabel `cloakingdevice` (+0x144)
    int32_t phaserBeams = 1;             // numberOfPhaserBeams (+0x4c, 0x494871): the beams it holds at once
    /** The weapons system's energy (0x4948b3 to 0x494910): what restores it and what its weapons take. */
    ///@{
    float energyReplenish = 1;     // weaponsEnergyReplenishRate (+0x44): a second, by performance and power
    float poolDiminish = 1;        // weaponPoolDiminishRate (+0x60): the beams' drain's share
    float energyPerPulse = 0.001f; // energyPerPulsePhaser (+0x68): each pulse's shot
    ///@}
    std::vector<WeaponDefinition> weapons;
};

/** A craft's definition read for damage; its weapons from `weapon1` on, those that are weapons. */
CombatDefinition readCombatDefinition(const GameFiles &files, const OdfObject &craft);

/**
 * A shot under way: a torpedo or pulse flying, or a beam held on its
 * target (the Phaser ordnance, vtable 0x6e0d54), its `age` the seconds
 * it has been held (+0x170).
 */
struct Shot {
    WeaponKind kind = WeaponKind::kPhoton;
    int32_t target = 0;
    size_t weapon = 0; // in CombatDefinition::weapons
    std::array<float, 3> at = {0, 0, 0};
    std::array<float, 3> velocity = {0, 0, 0};
    float age = 0; // seconds
};

/** A craft's state in a fight. */
struct CraftCombat {
    ShipSystem hull;
    Shields shields;
    ShipSystem engines;
    ShipSystem sensors;
    ShipSystem weapons;
    /** Its power to the shields and the like ([+0x1bc]+0x14): a third, as STL12's crafts keep it (traced). */
    float energy = 1.0f / 3;
    /** The game's time it was last hit by an enemy (+0x174, set by 0x488a30). */
    float lastAttacked = -1e30f;
    bool autoRepair = true; // +0x275, set as it is made (0x4ae66d)
    /** Dying (+0x39e): the explosion's seconds left (+0x334) before it is removed. */
    bool dying = false;
    float dyingTimer = 0;
    /**
     * What fires, and at what: the player's fire key's press, which asks
     * its phasers to fire once (0x4a6c30 into 0x493e60), and the target
     * its commands give; or an attack's (World::attack), the AI's
     * phasers fired by its choice of weapons (World::choose).
     */
    bool firingPhasers = false;
    bool firingPhotons = false;
    int32_t target = 0;
    /** The AI attacked its target last pass, so may choose its weapons (0x445b40 into 0x443850). */
    bool attacking = false;
    /** Seconds before the AI chooses its weapons again (+0x410). */
    float weaponTimer = 0;
    /** Its pulses fired last pass, which keeps them firing (the weapons system's +0xac). */
    bool pulsesFiring = false;
    /** Its beams held (the weapons system's +0x9c), while its energy lasts. */
    bool beamsFiring = false;
    /** The weapons system's energy (+0x8c), 0 to 1; full as it is made (traced). */
    float weaponsEnergy = 1;
    /** A weapon fired (0x634990's +0x44), to shoot at its next step (0x637b50). */
    std::vector<uint8_t> fired;
    /** Its cloaking device engaged (the device's +0x68, by +0x2a4 and +0x2ac). */
    bool cloaked = false;
    std::vector<float> cooldown; // a weapon's seconds before it may fire again (a pulse's +0x34)
    std::vector<Shot> shots;
};

/** A craft's systems as it is made: each at its most (0x4846e0, 0x4851c0, 0x48f680, 0x488b50). */
CraftCombat makeCombat(const CombatDefinition &d, const CombatSettings &s);

/**
 * Hull's most (0x4900e0): hullLevel over 2000, times the base hull hit
 * points and their weight, and the base again times one less the weight.
 */
float hullHitPoints(int32_t level, const CombatSettings &s);
/** The shields' hit points (0x48f6da), in the same way of shieldsLevel. */
float shieldHitPoints(int32_t level, const CombatSettings &s);

/** The damage a hit brings (the 7 words Craft's +0xd4 is given). */
struct Hit {
    int32_t target = 0;
    float amount = 0;
    int32_t system = 0;   // +4: a system aimed at, 0 for none
    int32_t kind = 0;     // +8: 2 aimed at a system, which the shields' energy and the plating don't change
    int32_t attacker = 0; // +0x10
    int32_t weapon = 0;   // +0x18: 1 a phaser's, 2 a photon's
};

/** What the hit's single-player modifiers ask of the game. */
struct HitRules {
    int32_t playerTeam = 1; // the player's team (0x4804b0)
    /** The difficulty (0x5a5640): 1 easy, 2 hard, else neither. */
    int32_t difficulty = 0;
    int32_t retries = 0; // the mission's retries ([0x7cae24]+0x7c)
};

/** What a hit did. */
struct HitResult {
    bool taken = false; // not passed over
    float shieldsTook = 0;
    float hullTook = 0;
    int32_t systemHit = -1; // the system a random one picked: 1 shields, 2 engines, 3 sensors, 4 weapons
    bool killed = false;
};

/**
 * A hit taken by a craft as the program takes it (0x4aaf40): passed over
 * when its amount isn't more than 0 or the craft is dead; in the single
 * player's game, one on the player's team by cfg_SPPlayerDamageModifier
 * and the retries and difficulty, one by the player's on another by
 * cfg_SPAIDamageModifier; then its shields, plating, the weapon's
 * modifiers, a random system and the hull (0x4a4ee0, 0x4a5740). Its random
 * numbers are drawn from `random`.
 * @param targetTeam the craft's
 * @param attackerTeam the attacker's team, -1 when it isn't there
 * @param spared the craft's hull and systems take nothing: one with
 *        +0x43c set (0x4a575b), the shields still do
 */
HitResult takeHit(CraftCombat &c, const CombatDefinition &d, const Hit &hit, int32_t targetTeam, int32_t attackerTeam,
                  bool spared, const CombatSettings &s, const HitRules &rules, ProgramRandom &random);

/**
 * The shields' recharge each cycle (0x48f860, 0x48f980), unless disabled:
 * by their level, the craft's energy, how far down they are (at least
 * cfg_minShieldFractionWeight), their performance and, while the craft was
 * attacked within the last second (0x4867a0), the under-attack modifier.
 * Under 0 they go down, to their disableTime under 0, and stay down until
 * back to cfg_shieldsOnlineThreshold of their most.
 */
void rechargeShields(CraftCombat &c, float dt, float now, const CombatSettings &s);

/**
 * The systems' repair each cycle (0x4aa5c0), while autoRepair: repairRate
 * a second shared out among those lacking health by what each lacks.
 */
void repairSystems(CraftCombat &c, const CombatDefinition &d, float dt, const CombatSettings &s);

/**
 * How much a beam's hit takes (0x5e0b50): the weapon's damage times
 * cfg_phaserDamageMultiplier and one more than its seconds held times
 * cfg_phaserIntensityDamageModifier, by how far its target is over its
 * reach: within a half, 0.707 and 0.866 of it its full, three-quarter and
 * half damage's settings, beyond that, or at one of them, the quarter's.
 * @param held its seconds held, this pass's with them
 * @param distanceSquared from the beam's craft to its target, squared
 * @param reach the weapon's, as the AI reckons it (vfunc +0x34)
 */
float beamDamage(const WeaponDefinition &w, float held, float distanceSquared, float reach, const CombatSettings &s);
/**
 * What of a beam's damage a craft is hit for (0x5d36f3, [0x748a24]): a
 * planet (vfunc +0x18) takes the whole.
 */
constexpr float kBeamOnCraft = 0.4f;

/**
 * The weapons system's energy each pass (0x4939a0): none while the
 * system is disabled; while its beams are held, less cfg's
 * g_weaponsDiminish times poolDiminish a second, the beams and pulses
 * stopped once it is gone; else restored by energyReplenish times the
 * system's performance and the craft's power (0x492600), to 1 at most.
 * @return Whether its pulses may fire on this pass: not once the energy is gone.
 */
bool stepWeaponsEnergy(CraftCombat &c, const CombatDefinition &d, float dt, const CombatSettings &s);
/**
 * Whether a craft's beams may be fired, by its energy (0x493e60): over
 * g_AiEnergyThreshold and cfg_minWeaponEnergyToFirePhasers for the AI's,
 * over the latter for the player's.
 */
bool beamsMayFire(float energy, bool ai, const CombatSettings &s);
/**
 * The angle, in radians, between a hardpoint's axis and the way to its
 * target (0x439c30): the cosine's size worked out from the dot product
 * squared over both lengths squared, its sign the dot product's; none if
 * either is nothing.
 */
double hardpointAngle(const std::array<float, 3> &axis, const std::array<float, 3> &way);
/** Whether its pulses may be fired (0x4937a0): the energy over energyPerPulse, and numberOfPhaserBeams over none. */
bool pulsesMayFire(float energy, const CombatDefinition &d);

/**
 * Whether a weapon reaches its target (0x635270, by vfunc +0x30): the
 * distance between them, squared, under its reach (vfunc +0x34) and the
 * two crafts' radii together, squared.
 */
bool withinReach(float reach, float ownRadius, float targetRadius, float distanceSquared);
/**
 * Whether a shot's way in a pass, from one point to another, comes
 * within a radius of a centre: the way's nearest point to it.
 */
bool passesWithin(const std::array<float, 3> &from, const std::array<float, 3> &to, const std::array<float, 3> &centre,
                  float radius);
/**
 * The seconds a weapon's waits run down in a pass (0x634f30): the pass's,
 * quickened by the craft's power to its weapons ([+0x1bc]+0x10) times
 * weaponRateBoost, and one.
 */
double weaponSeconds(float dt, float weaponsPower, const CombatSettings &s);
/**
 * A pulse cannon's wait, run down each pass (0x635042): what is left, if
 * more than nothing, less the weapon's seconds (weaponSeconds()); it may
 * shoot once that is nothing or less.
 */
float pulseWait(float left, double seconds);
/**
 * The wait a pulse cannon's shot adds (0x636600, 0x63a640): its
 * shotDelay times one and a draw of 0.05's share from the program's
 * random numbers.
 */
float pulseDelay(const WeaponDefinition &w, ProgramRandom &random);

} // namespace reluva::stlegacy
