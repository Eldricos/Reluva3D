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
    Engines engines;
};

/**
 * Its engines' top speed for one asked (0x484950): the mission's when
 * given, else their figure between the definition's lowest and highest
 * by their level, times their performance; no more than `asked`.
 */
float engineTopSpeed(const FlightDefinition &d, const EngineSettings &s, const Engines &e, float asked);

/**
 * One step of a craft's flight (0x4bfd80): its turns and speed for where
 * it steers, then its place and axes moved by them.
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
