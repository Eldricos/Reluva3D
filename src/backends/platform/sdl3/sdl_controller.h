// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "backends/platform/sdl3/sdl_system.h"

#include <vector>

namespace reluva {

/** SdlSystem's game controller (sdl_controller.cpp): a gamepad, or a wheel. */
struct SdlSystem::Controller {
    SDL_Gamepad *gamepad = nullptr;
    SDL_Joystick *wheel = nullptr; // a wheel, or a joystick with forces, with no gamepad layout
    bool isWheel = false;
    std::string deviceKey;   ///< Identity captured when this device was opened.
    bool inputArmed = false; ///< Require neutral calibrated controls after opening.
    std::vector<std::pair<std::string, std::string>> bindingAliases; ///< Cached mappings for this opened device.
    // A wheel's pedals by axis (-1: found as they rest), and the end each
    // of its axes rests at: where it's first seen at one (0 until then).
    int accelerator = -1;
    int brake = -1;
    int pedalAxis[2] = {-1, -1};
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
    bool rumble = false;
    uint16_t rumbleLow = 0;
    uint16_t rumbleHigh = 0;
    uint64_t rumbleSentMs = 0;
    bool rumbleStopPending = false;     ///< Never refresh a previous active command after requesting stop.
    settings::ForceRetry forceRetry[6]; ///< Constant, spring, damper, periodic, rumble, centring.
    uint32_t forceWarnings = 0;         ///< Once per opened device and failure category.

    // Effects (System::addGamepadEffect), each played by the haptic device
    // if it can play its wave, else felt in the rumble.
    struct Effect {
        bool used = false;
        GamepadEffect effect;
        int haptic = -1; // its haptic effect; -1: felt in the rumble
        bool playing = false;
        uint32_t iterations = 1;
        uint64_t startMs = 0;
    };
    std::vector<Effect> effects;
    // The rumble's motors (0-1) as the forces last asked, before the
    // effects add theirs.
    float forceLow = 0;
    float forceHigh = 0;

    /** The joystick under it, the gamepad's or the wheel; null if neither is open. */
    SDL_Joystick *joystick() const { return gamepad ? SDL_GetGamepadJoystick(gamepad) : wheel; }
    /** Whether it's open and still plugged in. */
    bool connected() const { return gamepad ? SDL_GamepadConnected(gamepad) : wheel && SDL_JoystickConnected(wheel); }
};

} // namespace reluva
