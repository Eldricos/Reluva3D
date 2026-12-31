// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// How the native game's crafts fly: the program's smooth control
// (SmoothControl, vtable 0x6c0b14; its update 0x4bfd80) with the engine
// figures it asks (EngineSystem, 0x484710 to 0x484e50), and the AI's
// steering along a path (CraftProcess, 0x441400, 0x43f050, 0x4bf210).
// See docs/engines/stlegacy/systems/native-game.md (Flight).

#include <array>
#include <cstdint>
#include <string_view>

namespace reluva::stlegacy {

class GameFiles;
struct OdfObject;

/**
 * A craft's flight figures: its physics definition's (`PhysicsFile`, read
 * as 0x4c4000 reads it) and its engines' levels (0x4843c0). Angles are in
 * radians, speeds in game units a second.
 */
struct FlightDefinition {
    bool found = false; // a physics definition was read
    float maxShipSpeed = 0;
    float minShipSpeed = 0;
    float maxForwardAccel = 0;
    float minForwardAccel = 0;
    float maxBackwardAccel = 0;
    float minBackwardAccel = 0;
    /** Rates of turn about the craft's right (pitch), up (turn) and forward (bank) axes, at the engines' highest and lowest level. */
    ///@{
    float maxPitchOmega = 0;
    float minPitchOmega = 0;
    float maxTurnOmega = 0;
    float minTurnOmega = 0;
    float maxBankOmega = 0;
    float minBankOmega = 0;
    ///@}
    /**
     * Each rate's share at rest, and how it grows with the square root of
     * the speed's fraction of the top: (1 - at rest) over the root of the
     * definition's `...OmegaMaxSpeedFraction` and 1e-6 (0x4c414a).
     */
    ///@{
    float pitchAtRest = 0;
    float pitchSlope = 0;
    float turnAtRest = 0;
    float turnSlope = 0;
    float bankAtRest = 0;
    float bankSlope = 0;
    ///@}
    float pitchAlpha = 0;
    float turnAlpha = 0;
    float bankAlpha = 0;
    float maxBankAngle = 0; // `maxBankAngle` in degrees, taken to radians (0x4c4262)
    float minSpeedFractionForBank = 0;
    float maxSpeedFractionForBank = 0;
    /** Within it of its goal a craft's goal is brought nearer (0x4c0944). */
    float forwardControlDistance = 0;
    /**
     * Whether one of its systems (its definition's `weapon1`, `weapon2`
     * and on) is a warp drive: a definition of classLabel "warp", the
     * class Warp whose system the program finds by its tag 'WARP'
     * (0x4a79ee). Without one starting a warp does nothing (0x4a7940).
     */
    bool warpDrive = false;
    /** The craft's `enginesLevel`, and the levels its engines' figures are reckoned between (0x484900). */
    ///@{
    int32_t enginesLevel = 0;
    int32_t enginesMinLevel = 0;
    int32_t enginesMaxLevel = 0;
    ///@}
};

/**
 * The settings the engines' figures use, from config.cfg (registered at
 * 0x69b480 to 0x69b560), each as the program has it unless the file sets it.
 */
struct EngineSettings {
    float minSystemPerformance = 0.5f;   // cfg_minEngineSystemPerformance (0x73743c)
    float performanceSlope = 0.33333f;   // cfg_enginePerformanceSlope (0x737440)
    float minPower = 0.5f;               // cfg_minEnginePower (0x737444)
    float warpSpeedModifier = 2;         // cfg_WARP_SPEED_MODIFIER (0x737448)
    float accelMultiplier = 1;           // cfg_ACCEL_MULTIPLIER (0x73744c)
    float stopReduction = 0.1f;          // cfg_angularAccelerationStopReduction (0x737450)
    float directControlTurnModifier = 1; // cfg_directControlTurnModifier (0x737454)
    // The warp's (registered at 0x69c560 to 0x69cc10).
    float tooCloseToWarp = 1500;           // cfgTOO_CLOSE_TO_WARP (0x7395ec)
    float minWarpSpeed = 2000;             // cfg_minWarpSpeed (0x7395f0)
    float warpSuppressionTimer = 1;        // cfg_WARP_SUPRESSION_TIMER (0x739634), in seconds
    float planetWarpSuppression = 2;       // cfg_PLANET_WARP_SUPPRESSION_RADIUS_MULTIPLIER (0x73a968)
    float warpStopDistanceModifier = 0.1f; // cfg_warpStopDistanceModifier (0x73a7d0)
};

/** A craft's flight figures from its definition, and its physics definition's; `found` false without one. */
FlightDefinition readFlightDefinition(const GameFiles &files, const OdfObject &craft);
/** The settings config.cfg, then myconfig.cfg, give. */
EngineSettings readEngineSettings(const GameFiles &files);

/** What a craft's engines give and are asked for (EngineSystem). */
struct Engines {
    /** The mission's top speed (+0x30, 0 or more when given: 0x484950) and acceleration (+0x34, above 0: 0x484b10). */
    float topSpeed = -1;
    float acceleration = -1;
    /** The speed factor (+0x2c): above 1 at warp (0x4a5500). */
    float throttle = 1;
    /** The share of the craft's power they have (its power's +0xc); a third, as the crafts start (not traced further). */
    float power = 1.0f / 3;
    /** Their health over its most (+0x10 over +8). */
    float health = 1;
};

/**
 * How a value is taken towards a goal in the least time, its rate held
 * under a top and changed at most by an acceleration or a deceleration a
 * second (0x4be7f0): it speeds up, keeps its top, then slows to stop there,
 * in as many pieces of the time as that takes.
 */
struct Approach {
    float goal = 0;
    float acceleration = 0;
    float deceleration = 0;
    float top = 0;
    /** Stopped when the rate is under this and the value within `near` of the goal. */
    float slow = 0;
    float near = 0;
};

/**
 * Moves `value` and `rate` along an approach for `dt` seconds.
 * @return The acceleration of the last piece of the time: its sign the
 *         rate's way, 0 when it kept its top or stopped.
 */
float approach(float &value, float &rate, const Approach &a, float dt);

/**
 * A craft's warp: its smooth control's part (+0xc to +0x30), its warp
 * system's (Warp, vtable 0x6eaca4) and the craft's (+0x280, +0x284).
 */
struct Warp {
    /** The stages of a warp (+0x1c, 0x4b7cc0): their times are the program's. */
    enum Stage : int32_t {
        kNone = 0,
        kCharging = 1, // a second, the craft braking as it no longer steers
        kAligning = 2, // half a second more
        kJumping = 3,  // to 1.6 s from the second stage's start, at the warp's speed
        kAtWarp = 4,
        kDropping = 5, // out of warp, for a pass (the stretch it undoes isn't kept)
    };
    bool asked = false; // +0xc, m_tryWarp: the AI asks for it (0x4a3930)
    bool used = false;  // +0x28, m_useWarp
    int32_t stage = kNone;
    float timer = 0;      // +0x24, m_warpTimeDelta: seconds in the stage, from the second for the third
    float startSpeed = 0; // +0x20: the speed it charged at, which it drops out of warp at, or more
    /** How far its goal is, squared (+0x30, 0x4b7900); 0 once it passed it at warp. */
    float goal2 = 1e30f;
    bool engaged = false;  // the warp system's +0x58: set the pass after it starts
    bool starting = false; // the warp system's +0x44: asked to start this pass
    /** Near enough a planet or a starbase not to warp (+0x280), checked each cfg_WARP_SUPRESSION_TIMER (+0x284). */
    bool inhibited = false;
    float inhibitTimer = 0;
    /** The craft's sphere's radius (its node's +0x50), which its stop distance grows with. */
    float radius = 0;
};

/** A craft's flight as its smooth control keeps it (+0x2e0), and what the AI asks of it. */
struct FlightState {
    /** Its velocity (+0x118) and its rates of turn about its right, up and forward axes (+0xf4). */
    std::array<float, 3> velocity = {0, 0, 0};
    std::array<float, 3> omega = {0, 0, 0};
    /** Where it steers for, from its position (+0xe0), and the way it wants to be going there (+0xec). */
    std::array<float, 3> steer = {0, 0, 0};
    std::array<float, 3> endDirection = {0, 0, 0};
    /** How far it has to go, to stop there (+0x104). */
    float goalDistance = 0;
    bool steering = false; // +0xf8
    /** 1 while it follows a point (+0x110). */
    int32_t mode = 0;
    /** The speed the AI asks (+0x18). */
    float desiredSpeed = 0;
    /** The speed it is set to keep while it follows no point (+0xfc); steerFor() clears it. */
    float keepSpeed = 0;
    Engines engines;
    Warp warp;
};

/**
 * What the player's keys ask of a craft flown directly. The program's keys
 * reach the craft through its interface's events (PitchControlAlive at
 * 0x544ef0, the throttle's at 0x547d70), which Reluva doesn't have yet:
 * these are Reluva's own, for flyDirect().
 */
struct DirectControl {
    /** Right less left, and up less down: -1, 0 or 1. */
    float turn = 0;
    float pitch = 0;
    /** The share of its engines' top speed it keeps, 0 to 1. */
    float throttle = 0;
};

/**
 * Its engines' top speed for one asked (0x484950): the mission's when
 * given, else their figure between the definition's lowest and highest
 * by their level, times their performance; no more than `asked`.
 */
float engineTopSpeed(const FlightDefinition &d, const EngineSettings &s, const Engines &e, float asked);

/**
 * The engines' speed by their level alone (0x484950 asked without its
 * second argument): the mission's when given, else the definition's
 * between its lowest and highest, before power, health and warp.
 */
float engineLevelSpeed(const FlightDefinition &d, const Engines &e);
/**
 * The speed at warp (0x4850a0): the mission's top speed when above 0, else
 * the engines' by their level, power and health, times 10 and
 * cfg_WARP_SPEED_MODIFIER.
 */
float warpSpeed(const FlightDefinition &d, const EngineSettings &s, const Engines &e);
/**
 * How far a goal has to be for a craft to warp to it (0x4a4770):
 * cfgTOO_CLOSE_TO_WARP, times its warp speed over cfg_minWarpSpeed when
 * that isn't 0.
 */
float warpLimit(const FlightDefinition &d, const EngineSettings &s, const Engines &e);
/**
 * How near its goal, squared, a craft at warp drops out of it (0x4b76e0):
 * from the speed it would slow to, its warp speed, and its sphere; -1 when
 * its warp is no faster.
 */
float warpStopDistance2(const FlightState &f, const FlightDefinition &d, const EngineSettings &s);
/**
 * Whether a craft may warp now (0x4a7820): not inhibited, its engines at
 * 0.6 of their health or more. The program also asks that its warp system
 * be ready, which Reluva takes it always is.
 */
bool canWarp(const FlightState &f, const EngineSettings &s);
/**
 * What a craft whose AI asks to warp does as it is pointed at its goal
 * (0x4b7810, from 0x4bf323): at warp, it keeps on short of where it drops
 * out; else it starts once facing within 0.999 of the point it steers for
 * (0x4bfce0). Not let warp, it stops.
 * @param transform Its node's, whose position and forward it faces by.
 */
void askWarp(FlightState &f, const std::array<float, 12> &transform, const std::array<float, 3> &point,
             const FlightDefinition &d, const EngineSettings &s);
/**
 * A craft flown by keys for `dt` seconds, by fly(): turning towards a
 * point a quarter turn off its forward the keys' way, keeping its
 * throttle's share of its top speed. Reluva's own (see DirectControl).
 */
void flyDirect(std::array<float, 12> &transform, FlightState &f, const DirectControl &c, const FlightDefinition &d,
               const EngineSettings &s, float dt);
/** Starts a warp (0x4a7940): with a warp drive not yet engaged, the throttle goes to 10. */
void startWarp(FlightState &f, const FlightDefinition &d);
/** Ends one (0x4a7a40): at warp, the throttle back to 1, the warp drive off and the AI no longer asking. */
void stopWarp(FlightState &f);
/**
 * Sets a craft's throttle as its engines take one (0x4847e0): above
 * both 1 and the throttle, it goes to warp's 10 if the craft may warp
 * now, else stays; at warp, one under it gives 1, any other leaves it;
 * else 0 to 1, under 0 giving 0 and over 1 giving 1. At warp the program
 * also keeps a craft's throttle when one of two flags isn't clear
 * (+0x1e0, +0x43c), which Reluva's craft never set.
 */
void setThrottle(FlightState &f, float throttle, const EngineSettings &s);

/**
 * One step of a craft's flight (0x4bfd80): its turns for where it
 * steers, its warp's stage (0x4b7cc0), its speed, then its place and axes
 * moved by them.
 * @param transform Its node's: right, up and forward rows, then its position.
 */
void fly(std::array<float, 12> &transform, FlightState &f, const FlightDefinition &d, const EngineSettings &s,
         float dt);

/** A path the AI follows to its next point (0x420a90 plans it): here straight there from where it was. */
struct PathLeg {
    std::array<float, 3> from = {0, 0, 0};
    std::array<float, 3> to = {0, 0, 0};
};

/**
 * A vector at unit length as the program makes one (0x4083c0): each
 * part times one over its length, kept as floats; none for one whose
 * every part is under 1e-6.
 */
std::array<float, 3> unitOf(const std::array<float, 3> &v);

/**
 * Where on a leg a craft at `at` steers for (0x43f050): `ahead` beyond the
 * nearest point of it, no further than its end.
 */
std::array<float, 3> pointAhead(const PathLeg &leg, const std::array<float, 3> &at, float ahead);

/**
 * How far ahead a craft steers (0x4c15e0): twice its speed, or six times
 * its radius when that is more.
 */
float lookAhead(const FlightState &f, float radius);

/**
 * Points a craft's flight at a place to steer for and a goal to stop at
 * (0x4bf210, with 0x4be730), from its position `at`.
 */
void steerFor(FlightState &f, const std::array<float, 3> &at, const std::array<float, 3> &point,
              const std::array<float, 3> &goal);

} // namespace reluva::stlegacy
