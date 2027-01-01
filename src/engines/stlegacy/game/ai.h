// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/stlegacy/game/combat.h"

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::stlegacy {

class GameFiles;
struct OdfObject;

/** The middle orbits are about: a planet's node's position (0x485cf0), not +0xe8. */
struct Orbit {
    std::array<float, 3> centre = {0, 0, 0};
    /** How far from the middle it goes: the two spheres and 700 more (0x732c20). */
    float radius = 0;
    /** Round the other way, as for a planet turning backwards (its +0xf8 under 0, 0x44122b). */
    bool back = false;
};

/**
 * config.cfg's settings for the AI's attacks and its reckoning of its
 * weapons' and sensors' reach, as the program registers them (0x69a3e0
 * and on, 0x6a4467, 0x69b737); without the file, or a name, the
 * program's own.
 */
struct AttackSettings {
    /** cfg_AICONTROLLED_DEFAULT_MANEUVER (0x732e40): 1 has every attack fly by; 0 in each release's file. */
    int32_t defaultManoeuvre = 1;
    float flybyLength = 0.75f;     // cfgFLYBY_LENGTH_MODIFIER (0x732e28)
    float flybyRecalc = 2;         // cfgFLYBY_RECALC_DISTANCE_COEFF (0x732e2c)
    float flybyRadius = 0.3f;      // cfgFLYBY_RADIUS_MODIFIER (0x732e30)
    float flybyFocusRadius = 0.1f; // cfgFLYBY_FOCUS_RADIUS_MODIFIER (0x732e34): the player's own
    float cloverleafRadius = 1.1f; // cfgCLOVERLEAF_RADIUS_MODIFIER (0x732e24)
    float cloverleafHeight = 500;  // cfg_cloverleafYThreshold (0x732e44)
    float weaponRange = 2.5f;      // cfg_weaponRange (0x752754)
    float weaponRangeWeight = 1;   // cfg_weaponRangeWeight (0x752758)
    float sensorRange = 1;         // cfg_baseSensorRange (0x737ec8)
    float sensorRangeWeight = 1;   // cfg_baseSensorRangeWeight (0x737ecc)
    /** CFG_AI_CRAFT_WEAPON_DECISION_TIMER (0x7395e4): the seconds between the AI's choices of weapons, as a mean. */
    float weaponDecisionTimer = 1;
};

/** config.cfg's and myconfig.cfg's AttackSettings, by name (GameFiles::findByName). */
AttackSettings readAttackSettings(const GameFiles &files);

/**
 * What a draw from the program's random numbers is for, the AI's and
 * its weapons': the order of the hosted trace's (TracedDraw).
 */
enum class AiDraw { kManoeuvre, kSide, kHeight, kWeapons, kChoice, kShot };
/**
 * The program's random numbers a draw is made from, given what it is
 * for: the world's, which a comparison may first set to the hosted
 * program's state for that draw (World::giveDraws).
 */
using AiRandom = std::function<ProgramRandom &(AiDraw)>;

/** The manoeuvres an attack flies (the AI's +0x17c), by the numbers the program gives them. */
enum class Manoeuvre : int32_t {
    kNone = 0,
    kFlyBy = 1,
    kChase = 8,
    kCloverleaf = 0xb,
    /** The circle's number depends on a path through 0x4429c0 not followed: Reluva's own. */
    kCircle = -1,
};

/** What a craft's definition gives its attacks (0x4b1839 to 0x4b1894, 0x4b1811). */
struct AttackDefinition {
    /** chanceFlyBy and the rest (+0x280 to +0x28c), each 0.25 unless given. */
    ///@{
    float flyBy = 0.25f;
    float circle = 0.25f;
    float cloverleaf = 0.25f;
    float chase = 0.25f;
    ///@}
    /** weaponsLevel and sensorsLevel, their systems' +4: 1000 unless given, as the hull's (assumed). */
    ///@{
    int32_t weaponsLevel = 1000;
    int32_t sensorsLevel = 1000;
    ///@}
};

/** A craft definition's AttackDefinition. */
AttackDefinition readAttackDefinition(const OdfObject &craft);

/**
 * The reach the AI reckons a weapon has (vfunc +0x34, 0x6311f0 into
 * 0x6350a0): its range times cfg_weaponRange, by the weapons system's
 * level out of 2000 as cfg_weaponRangeWeight weighs it, times the
 * system's performance.
 */
float weaponReach(const WeaponDefinition &w, int32_t weaponsLevel, float performance, const AttackSettings &s);

/** The reaches the weapons system keeps of its weapons as each is added (0x492380). */
struct WeaponReaches {
    float least = 0;  // +0x5c, of the phasers and torpedoes
    float most = 0;   // +0x60
    float photon = 0; // +0x6c, the torpedoes' most
    /** The flybys' own: the torpedoes' when there are any (0x4445f0, 0x4435ce). */
    float flyBy() const { return photon > 0 ? photon : most; }
};
WeaponReaches weaponReaches(const std::vector<WeaponDefinition> &weapons, int32_t weaponsLevel, float performance,
                            const AttackSettings &s);

/**
 * The seconds before the AI chooses its weapons again, once it has
 * (0x4a6a96): a draw of 1.5's share from the program's random numbers,
 * and a half, times weaponDecisionTimer.
 */
float nextWeaponTimer(ProgramRandom &random, const AttackSettings &s);

/**
 * How far the sensors reach (vfunc +4, 0x48f400): cfg_baseSensorRange
 * by their level out of 2000, as its weight weighs it; nothing while
 * they're disabled. The long range sensors' multiplier, which a flag
 * not followed (+0x33d) turns on, isn't taken.
 */
float sensorReach(int32_t sensorsLevel, bool disabled, const AttackSettings &s);

/**
 * The manoeuvre an attack begins with (0x442d24 to 0x442e53): the
 * player's craft's (+0x1e0) flies by; others too while the setting says
 * to, else one draw of 0 to 1 against the chances, cloverleaf first,
 * then circle and chase, and otherwise a flyby. Without a target, none.
 * Whether a chase is let (0x4423b0) isn't followed: it always is.
 */
Manoeuvre chooseManoeuvre(bool player, bool target, const AttackDefinition &d, const AttackSettings &s,
                          const AiRandom &random);

/** A flyby's state in the AI (+0x180 to +0x210). */
struct FlyBy {
    bool active = false;                    // +0x18c: the point chosen
    bool side = false;                      // +0x18d: which side of the target it passes
    std::array<float, 3> start = {0, 0, 0}; // +0x180: the craft's node where it was chosen
    std::array<float, 3> aside = {0, 0, 0}; // +0x1f0: beside the target
    std::array<float, 3> goal = {0, 0, 0};  // +0x1fc: beyond that, at the target's height
    std::array<float, 3> point = {0, 0, 0}; // +0x208: the target's point it was chosen about
};

/**
 * How far beside a craft a flyby passes (0x4445e0): half as far again as
 * the two spheres, but no further than the target's sphere and the
 * flyby reach. For a target that isn't a craft the reach is the
 * setting's share of it, the player's own share for the player's.
 */
float flyByRadius(float targetSphere, float ownSphere, bool targetCraft, bool player, float reach,
                  const AttackSettings &s);

/**
 * The point a flyby is about (0x444716): the target's +0xe8, its height
 * 200 nearer 0 when above 150 or below -150.
 */
std::array<float, 3> flyByAim(const std::array<float, 3> &target);

/**
 * A flyby's goal this pass (0x4433c0), before the map's extent holds it.
 * Once a pass begins with none chosen it is chosen from the craft's node
 * `node`: a side drawn (one draw of 2), `aside` the radius from `aim`
 * across the way from the node to it, `goal` beyond that by the
 * target's sphere (by the flyby length of the reach for a craft with no
 * torpedoes), at the aim's height. It is let go, to be chosen anew the
 * next pass from the other side, once the node is within 20 of the goal
 * (0x736c40), or the goal is further from the target's node than the
 * recalculation's share of the reach.
 */
std::array<float, 3> flyByGoal(FlyBy &f, const std::array<float, 3> &node, const std::array<float, 3> &aim,
                               float radius, const WeaponReaches &reach, float targetSphere, bool targetCraft,
                               const std::array<float, 3> &targetNode, const AttackSettings &s, const AiRandom &random);

/** A cloverleaf's size about its target (0x445150). */
struct Cloverleaf {
    float radius = 0; // of each loop, at least 50 (0x6b08c8)
    float offset = 0; // of each loop's middle from the target, in x and in z
};
/**
 * The loops are the setting's share of the target's sphere and 42 more
 * (0x6b08d0) wide, no wider than the weapons' most; and so they and the
 * target's sphere fit in the sensors' reach (0x4451bc).
 */
Cloverleaf cloverleafSize(float targetSphere, float mostReach, float sensors, const AttackSettings &s);

/**
 * The orbit a cloverleaf steers on (0x444790), about `aim` (the target's
 * +0xe8) for a craft at `at` going `velocity`: round the aim itself at
 * the offset, as orbits go, when a corner beyond the loops on the
 * craft's side is out of the map's extent (0x4430b0); else backwards
 * round the loop's middle that its place and its way pick, at its own
 * height, or within 100 of the aim's by one draw of 200 when more than
 * the height setting from it.
 */
Orbit cloverleafOrbit(const Cloverleaf &c, const std::array<float, 3> &aim, const std::array<float, 3> &at,
                      const std::array<float, 3> &velocity, const std::array<float, 3> &low,
                      const std::array<float, 3> &high, const AttackSettings &s, const AiRandom &random);

/**
 * A point kept within the map's extent, `low` to `high`, `edge` in from
 * it (0x482700), the least winning when they cross.
 */
std::array<float, 3> withinExtent(const std::array<float, 3> &p, const std::array<float, 3> &low,
                                  const std::array<float, 3> &high, float edge);

} // namespace reluva::stlegacy
