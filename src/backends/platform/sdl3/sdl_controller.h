// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "backends/platform/sdl3/sdl_system.h"

namespace reluva {

// How a force is told to SDL's haptics (sdl_controller.cpp).

/** An effect of `type` lasting until changed, along X from +X, its strength not set. */
SDL_HapticEffect effectOf(uint16_t type);
/** A steady or periodic push of `x` along X and `y` along Y, each -1..1, from the way they add up to. */
SDL_HapticEffect pushOf(uint16_t type, float x, float y);
/** The spring (`spring`) or damper of `force`; with `twoAxes`, along Y as well. */
SDL_HapticEffect conditionOf(const GamepadForce &force, bool spring, bool twoAxes);
/**
 * How strong, 0..100, a stick's own centring is to be: all of it while the
 * game's forces have no spring, so that it's never limp, and in place of
 * the game's spring where the stick can't be given one (`springs` false).
 */
int stickCentring(const GamepadForce &force, bool springs);

/** SdlSystem's game controller (sdl_controller.cpp): a gamepad, a wheel or a flight stick. */
struct SdlSystem::Controller {
    SDL_Gamepad *gamepad = nullptr;
    SDL_Joystick *raw = nullptr; // a wheel or stick with no gamepad layout
    bool isWheel = false;
    bool isStick = false;
    std::string deviceKey;   ///< Identity captured when this device was opened.
    bool inputArmed = false; ///< Require neutral calibrated controls after opening.
    std::vector<std::pair<std::string, std::string>> bindingAliases; ///< Cached mappings for this opened device.
    // A wheel's pedals by axis (-1: found as they rest), and the end each
    // of its axes rests at: where it's first seen at one (0 until then).
    int accelerator = -1;
    int brake = -1;
    int pedalAxis[2] = {-1, -1}; ///< The first is a stick's twist, if it's a stick.
    float rest[32] = {};

    // Forces: the haptic device and an effect for each kind it can do (-1
    // none yet), or else the pad's rumble, sent again before it runs out.
    SDL_Haptic *haptic = nullptr;
    settings::ForceRetry hapticOpenRetry;
    bool hapticOpenPending = false;
    uint64_t hapticReopenAfter = 0;
    uint32_t features = 0;
    int constant = -1;
    int spring = -1;
    int damper = -1;
    int periodic = -1;
    bool periodicSquare = false;
    bool autoCentre = true;
    int autoCentreGain = 100;
    int appliedAutoCentre = -1;
    bool twoAxes = false; ///< A stick's or pad's haptics, which push along Y too.
    bool rumble = false;
    uint16_t rumbleLow = 0;
    uint16_t rumbleHigh = 0;
    uint64_t rumbleSentMs = 0;
    bool rumbleStopPending = false;     ///< Never refresh a previous active command after requesting stop.
    settings::ForceRetry forceRetry[6]; ///< Constant, spring, damper, periodic, rumble, centring.
    uint32_t forceWarnings = 0;         ///< Once per opened device and failure category.

    /** Tells a wheel or a stick from a pad, once it's open. */
    void findKind();
    /** The joystick under it, the gamepad's or `raw`; null if neither is open. */
    SDL_Joystick *joystick() const { return gamepad ? SDL_GetGamepadJoystick(gamepad) : raw; }
    /** Whether it's open and still plugged in. */
    bool connected() const { return gamepad ? SDL_GamepadConnected(gamepad) : raw && SDL_JoystickConnected(raw); }
};

} // namespace reluva
