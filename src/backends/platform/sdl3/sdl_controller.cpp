// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Game controllers for SdlSystem: the first pad connected (SDL's gamepads),
// or else the first racing wheel (a joystick SDL knows as one), or else the
// first joystick with forces; and the forces they're to give: a wheel's
// motor or a joystick's through SDL's haptics, a pad's rumble otherwise.

#include "backends/platform/sdl3/sdl_controller.h"

#include <algorithm>
#include <cmath>

namespace reluva {

namespace {

// An effect of `type` lasting until changed, on X (the wheel), from +X as
// a positive level: DirectInput's way (GamepadForce), which SDL shares.
SDL_HapticEffect effectOf(uint16_t type) {
    SDL_HapticEffect e{};
    e.type = type;
    if (type == SDL_HAPTIC_CONSTANT) {
        e.constant.direction.type = SDL_HAPTIC_CARTESIAN;
        e.constant.direction.dir[0] = 1;
        e.constant.length = SDL_HAPTIC_INFINITY;
    } else if (type == SDL_HAPTIC_SINE || type == SDL_HAPTIC_SQUARE) {
        e.periodic.direction.type = SDL_HAPTIC_CARTESIAN;
        e.periodic.direction.dir[0] = 1;
        e.periodic.length = SDL_HAPTIC_INFINITY;
    } else {
        e.condition.direction.type = SDL_HAPTIC_CARTESIAN;
        e.condition.direction.dir[0] = 1;
        e.condition.length = SDL_HAPTIC_INFINITY;
    }
    return e;
}

int16_t level(float v) {
    return int16_t(std::lround(std::clamp(v, -1.0f, 1.0f) * 32767));
}

// Makes the effect if it isn't yet (and runs it, for ever), else changes it.
void apply(SDL_Haptic *haptic, int &id, const SDL_HapticEffect &e) {
    if (id < 0) {
        id = SDL_CreateHapticEffect(haptic, &e);
        if (id >= 0)
            SDL_RunHapticEffect(haptic, id, 1);
        return;
    }
    SDL_UpdateHapticEffect(haptic, id, &e);
}

// The haptic effect types for GamepadEffect::Wave, in its order.
constexpr uint16_t kWaveTypes[] = {SDL_HAPTIC_SINE,       SDL_HAPTIC_SQUARE,       SDL_HAPTIC_TRIANGLE,
                                   SDL_HAPTIC_SAWTOOTHUP, SDL_HAPTIC_SAWTOOTHDOWN, SDL_HAPTIC_CONSTANT};
constexpr uint32_t kWaves =
    SDL_HAPTIC_SINE | SDL_HAPTIC_SQUARE | SDL_HAPTIC_TRIANGLE | SDL_HAPTIC_SAWTOOTHUP | SDL_HAPTIC_SAWTOOTHDOWN;

// The wave as the device can play it: its own, else a sine or square; 0 if
// none.
uint16_t waveType(uint32_t features, GamepadEffect::Wave wave) {
    if (wave == GamepadEffect::Wave::kConstant)
        return features & SDL_HAPTIC_CONSTANT ? uint16_t(SDL_HAPTIC_CONSTANT) : uint16_t(0);
    for (const uint16_t type : {kWaveTypes[size_t(wave)], uint16_t(SDL_HAPTIC_SINE), uint16_t(SDL_HAPTIC_SQUARE)})
        if (features & type)
            return type;
    return 0;
}

SDL_HapticEffect hapticOf(const GamepadEffect &g, uint16_t type) {
    SDL_HapticEffect e{};
    e.type = type;
    auto envelope = [](float v) { return uint16_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 32767)); };
    const bool fades = g.lengthMs >= 0 && g.fadeMs > 0;
    if (type == SDL_HAPTIC_CONSTANT) {
        SDL_HapticConstant &c = e.constant;
        c.direction.type = SDL_HAPTIC_POLAR;
        c.direction.dir[0] = ((g.direction % 36000) + 36000) % 36000;
        c.length = g.lengthMs < 0 ? SDL_HAPTIC_INFINITY : uint32_t(g.lengthMs);
        c.delay = uint16_t(std::min<uint32_t>(g.delayMs, 65535));
        c.level = level(g.magnitude);
        c.attack_length = uint16_t(std::min<uint32_t>(g.attackMs, 65535));
        c.attack_level = envelope(g.attackMs > 0 ? g.attackLevel : g.magnitude);
        c.fade_length = uint16_t(fades ? std::min<uint32_t>(g.fadeMs, 65535) : 0);
        c.fade_level = envelope(fades ? g.fadeLevel : g.magnitude);
        return e;
    }
    SDL_HapticPeriodic &p = e.periodic;
    p.direction.type = SDL_HAPTIC_POLAR; // DirectInput's, as GamepadEffect's
    p.direction.dir[0] = ((g.direction % 36000) + 36000) % 36000;
    p.length = g.lengthMs < 0 ? SDL_HAPTIC_INFINITY : uint32_t(g.lengthMs);
    p.delay = uint16_t(std::min<uint32_t>(g.delayMs, 65535));
    p.period = uint16_t(std::clamp<uint32_t>(g.periodMs, 1, 65535));
    p.magnitude = level(g.magnitude);
    p.offset = level(g.offset);
    p.phase = uint16_t(g.phase % 36000);
    p.attack_length = uint16_t(std::min<uint32_t>(g.attackMs, 65535));
    p.attack_level = envelope(g.attackMs > 0 ? g.attackLevel : g.magnitude);
    p.fade_length = uint16_t(fades ? std::min<uint32_t>(g.fadeMs, 65535) : 0);
    p.fade_level = envelope(fades ? g.fadeLevel : g.magnitude);
    return e;
}

} // namespace

void SdlSystem::closeController() {
    if (!_controller)
        return;
    Controller &c = *_controller;
    if (c.haptic)
        SDL_CloseHaptic(c.haptic); // its effects with it
    if (c.gamepad) {
        SDL_RumbleGamepad(c.gamepad, 0, 0, 0);
        SDL_CloseGamepad(c.gamepad);
    }
    if (c.wheel)
        SDL_CloseJoystick(c.wheel);
    const int accelerator = c.accelerator;
    const int brake = c.brake;
    _controller = std::make_unique<Controller>();
    _controller->accelerator = accelerator;
    _controller->brake = brake;
}

void SdlSystem::setWheelPedals(int accelerator, int brake) {
    if (!_controller)
        _controller = std::make_unique<Controller>();
    _controller->accelerator = accelerator;
    _controller->brake = brake;
    _controller->pedalAxis[0] = _controller->pedalAxis[1] = -1;
}

bool SdlSystem::openController() {
    if (!_controller)
        _controller = std::make_unique<Controller>();
    if ((_controller->gamepad || _controller->wheel) && !_controller->connected())
        closeController();
    Controller &c = *_controller;
    if (c.gamepad || c.wheel)
        return true;
    int count = 0;
    if (SDL_JoystickID *ids = SDL_GetGamepads(&count)) {
        if (count > 0)
            c.gamepad = SDL_OpenGamepad(ids[0]);
        SDL_free(ids);
    }
    if (!c.gamepad)
        if (SDL_JoystickID *ids = SDL_GetJoysticks(&count)) {
            for (int i = 0; i < count && !c.wheel; ++i)
                if (SDL_GetJoystickTypeForID(ids[i]) == SDL_JOYSTICK_TYPE_WHEEL)
                    c.wheel = SDL_OpenJoystick(ids[i]);
            // Else a joystick with forces, as older games' force feedback
            // was made for.
            for (int i = 0; i < count && !c.wheel; ++i)
                if (SDL_Joystick *j = SDL_OpenJoystick(ids[i])) {
                    if (SDL_IsJoystickHaptic(j))
                        c.wheel = j;
                    else
                        SDL_CloseJoystick(j);
                }
            SDL_free(ids);
        }
    if (!c.gamepad && !c.wheel)
        return false;
    SDL_Joystick *j = c.joystick();
    c.isWheel = c.wheel || SDL_GetJoystickType(j) == SDL_JOYSTICK_TYPE_WHEEL;
    if (SDL_IsJoystickHaptic(j) && (SDL_WasInit(SDL_INIT_HAPTIC) || SDL_InitSubSystem(SDL_INIT_HAPTIC)))
        c.haptic = SDL_OpenHapticFromJoystick(j);
    if (c.haptic) {
        c.features = SDL_GetHapticFeatures(c.haptic);
        if (c.features & SDL_HAPTIC_GAIN)
            SDL_SetHapticGain(c.haptic, 100);
    }
    c.rumble = c.gamepad &&
               SDL_GetBooleanProperty(SDL_GetGamepadProperties(c.gamepad), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
    return true;
}

bool SdlSystem::readGamepad(GamepadState &out) {
    out = GamepadState{};
    if (!openController())
        return false;
    Controller &c = *_controller;
    out.wheel = c.isWheel;
    out.joystick = !c.gamepad && !c.isWheel;
    out.forceFeedback = c.haptic || c.rumble;
    out.rumbleOnly = c.rumble && !(c.haptic && c.features & (kWaves | SDL_HAPTIC_CONSTANT));
    updateRumble(false);

    if (c.gamepad) {
        const SDL_GamepadAxis axes[6] = {SDL_GAMEPAD_AXIS_LEFTX,        SDL_GAMEPAD_AXIS_LEFTY,
                                         SDL_GAMEPAD_AXIS_RIGHTX,       SDL_GAMEPAD_AXIS_RIGHTY,
                                         SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
        for (int i = 0; i < 6; ++i)
            out.axes[i] = std::max(-1.0f, float(SDL_GetGamepadAxis(c.gamepad, axes[i])) / 32767.0f);
        const SDL_GamepadButton buttons[kPadButtons] = {
            SDL_GAMEPAD_BUTTON_SOUTH,         SDL_GAMEPAD_BUTTON_EAST,           SDL_GAMEPAD_BUTTON_WEST,
            SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_BACK,           SDL_GAMEPAD_BUTTON_GUIDE,
            SDL_GAMEPAD_BUTTON_START,         SDL_GAMEPAD_BUTTON_LEFT_STICK,     SDL_GAMEPAD_BUTTON_RIGHT_STICK,
            SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_DPAD_UP,
            SDL_GAMEPAD_BUTTON_DPAD_DOWN,     SDL_GAMEPAD_BUTTON_DPAD_LEFT,      SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
        for (int i = 0; i < kPadButtons; ++i)
            if (SDL_GetGamepadButton(c.gamepad, buttons[i]))
                out.buttons |= 1u << i;
        if (const char *name = SDL_GetGamepadName(c.gamepad))
            out.name = name;
        return true;
    }

    // A wheel by its axes: the wheel on the first; the pedals as set, or
    // the first two after it found resting at an end (pressed, they move
    // to the other). Each pedal 0 up to 1 pressed.
    SDL_Joystick *j = c.wheel;
    const int axisCount = SDL_GetNumJoystickAxes(j);
    auto axis = [&](int i) { return i >= 0 && i < axisCount ? float(SDL_GetJoystickAxis(j, i)) / 32767.0f : 0.0f; };
    out.axes[0] = std::max(-1.0f, axis(0));
    for (int i = 1; i < std::min(axisCount, 16); ++i)
        if (c.rest[i] == 0 && std::fabs(axis(i)) > 0.9f)
            c.rest[i] = axis(i) > 0 ? 1.0f : -1.0f;
    const int chosen[2] = {c.accelerator, c.brake};
    for (int p = 0; p < 2; ++p) {
        if (c.pedalAxis[p] < 0) {
            if (chosen[p] >= 0) {
                c.pedalAxis[p] = chosen[p];
            } else {
                const int other = c.pedalAxis[1 - p] >= 0 ? c.pedalAxis[1 - p] : chosen[1 - p];
                for (int i = 1; i < axisCount; ++i)
                    if (i != other && i < 16 && c.rest[i] != 0) {
                        c.pedalAxis[p] = i;
                        break;
                    }
            }
        }
        const int a = c.pedalAxis[p];
        if (a < 1 || a >= 16 || c.rest[a] == 0)
            continue;
        const float v = std::clamp(axis(a), -1.0f, 1.0f);
        out.axes[p == 0 ? 5 : 4] = std::clamp((c.rest[a] - v) * c.rest[a] / 2, 0.0f, 1.0f);
    }
    // Its buttons as the pad's, in order, and its hat as the d-pad.
    for (int i = 0; i < std::min(SDL_GetNumJoystickButtons(j), int(kPadUp)); ++i)
        if (SDL_GetJoystickButton(j, i))
            out.buttons |= 1u << i;
    if (SDL_GetNumJoystickHats(j) > 0) {
        const uint8_t hat = SDL_GetJoystickHat(j, 0);
        if (hat & SDL_HAT_UP)
            out.buttons |= 1u << kPadUp;
        if (hat & SDL_HAT_DOWN)
            out.buttons |= 1u << kPadDown;
        if (hat & SDL_HAT_LEFT)
            out.buttons |= 1u << kPadLeft;
        if (hat & SDL_HAT_RIGHT)
            out.buttons |= 1u << kPadRight;
    }
    if (const char *name = SDL_GetJoystickName(j))
        out.name = name;
    return true;
}

void SdlSystem::setGamepadForce(const GamepadForce &f) {
    if (!_controller)
        return;
    Controller &c = *_controller;
    if (c.haptic) {
        if (c.features & SDL_HAPTIC_AUTOCENTER && f.autoCentre != c.autoCentre)
            SDL_SetHapticAutocenter(c.haptic, f.autoCentre ? 100 : 0);
        c.autoCentre = f.autoCentre;
        if (c.features & SDL_HAPTIC_CONSTANT) {
            SDL_HapticEffect e = effectOf(SDL_HAPTIC_CONSTANT);
            e.constant.level = level(f.constant);
            apply(c.haptic, c.constant, e);
        }
        for (const bool isSpring : {true, false}) {
            const uint32_t type = isSpring ? SDL_HAPTIC_SPRING : SDL_HAPTIC_DAMPER;
            if (!(c.features & type))
                continue;
            SDL_HapticEffect e = effectOf(uint16_t(type));
            const int16_t k = level(isSpring ? f.spring : f.damper);
            const uint16_t saturation =
                uint16_t(std::lround(std::clamp(isSpring ? f.springSaturation : 1.0f, 0.0f, 1.0f) * 65535));
            e.condition.right_coeff[0] = e.condition.left_coeff[0] = k;
            e.condition.right_sat[0] = e.condition.left_sat[0] = saturation;
            if (isSpring)
                e.condition.center[0] = level(f.springCentre);
            apply(c.haptic, isSpring ? c.spring : c.damper, e);
        }
        // A sine or square, made again when it changes from one to the other.
        const uint32_t wave = f.vibrationSquare ? SDL_HAPTIC_SQUARE : SDL_HAPTIC_SINE;
        if (c.features & wave) {
            if (c.periodic >= 0 && c.periodicSquare != f.vibrationSquare) {
                SDL_DestroyHapticEffect(c.haptic, c.periodic);
                c.periodic = -1;
            }
            c.periodicSquare = f.vibrationSquare;
            SDL_HapticEffect e = effectOf(uint16_t(wave));
            e.periodic.magnitude = level(f.vibration);
            e.periodic.period = uint16_t(std::clamp<uint32_t>(f.vibrationPeriodMs, 1, 65535));
            apply(c.haptic, c.periodic, e);
        }
        return;
    }
    if (c.rumble) {
        // A pad: the pushes on its heavy motor, the vibration on the light
        // one if it's quick (under a twentieth of a second), else the heavy.
        const bool quick = f.vibrationPeriodMs > 0 && f.vibrationPeriodMs < 50;
        c.forceLow = std::fabs(f.constant) + (quick ? 0 : f.vibration);
        c.forceHigh = quick ? f.vibration : 0;
        updateRumble(true);
    }
}

void SdlSystem::updateRumble(bool now) {
    if (!_controller || !_controller->rumble)
        return;
    Controller &c = *_controller;
    // The effects its haptics don't play, each on the motor its waves'
    // speed suits, as setGamepadForce's vibration.
    float low = c.forceLow;
    float high = c.forceHigh;
    const uint64_t ms = SDL_GetTicks();
    for (Controller::Effect &e : c.effects)
        if (e.used && e.playing && e.haptic < 0) {
            const float strength = gamepadEffectStrength(e.effect, e.iterations, ms - e.startMs);
            const bool quick = e.effect.wave != GamepadEffect::Wave::kConstant && e.effect.periodMs < 50;
            (quick ? high : low) += strength;
        }
    const auto motor = [](float v) { return uint16_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 65535)); };
    const uint16_t sendLow = motor(low);
    const uint16_t sendHigh = motor(high);
    // Sent when it changes, and again before it runs out.
    if (!now && sendLow == c.rumbleLow && sendHigh == c.rumbleHigh &&
        (!(sendLow || sendHigh) || ms - c.rumbleSentMs <= 500))
        return;
    c.rumbleLow = sendLow;
    c.rumbleHigh = sendHigh;
    SDL_RumbleGamepad(c.gamepad, sendLow, sendHigh, 1000);
    c.rumbleSentMs = ms;
}

int SdlSystem::addGamepadEffect(const GamepadEffect &effect) {
    if (!openController())
        return -1;
    Controller &c = *_controller;
    Controller::Effect e;
    e.used = true;
    e.effect = effect;
    if (c.haptic)
        if (const uint16_t type = waveType(c.features, effect.wave)) {
            const SDL_HapticEffect h = hapticOf(effect, type);
            e.haptic = SDL_CreateHapticEffect(c.haptic, &h);
        }
    if (e.haptic < 0 && !c.rumble)
        return -1;
    for (size_t i = 0; i < c.effects.size(); ++i)
        if (!c.effects[i].used) {
            c.effects[i] = e;
            return int(i);
        }
    c.effects.push_back(e);
    return int(c.effects.size() - 1);
}

void SdlSystem::playGamepadEffect(int effect, uint32_t iterations) {
    if (!_controller || effect < 0 || size_t(effect) >= _controller->effects.size())
        return;
    Controller &c = *_controller;
    Controller::Effect &e = c.effects[size_t(effect)];
    if (!e.used)
        return;
    e.playing = true;
    e.iterations = iterations;
    e.startMs = SDL_GetTicks();
    if (e.haptic >= 0)
        SDL_RunHapticEffect(c.haptic, e.haptic, iterations == 0 ? SDL_HAPTIC_INFINITY : iterations);
    else
        updateRumble(true);
}

void SdlSystem::stopGamepadEffect(int effect) {
    if (!_controller || effect < 0 || size_t(effect) >= _controller->effects.size())
        return;
    Controller &c = *_controller;
    Controller::Effect &e = c.effects[size_t(effect)];
    if (!e.used || !e.playing)
        return;
    e.playing = false;
    if (e.haptic >= 0)
        SDL_StopHapticEffect(c.haptic, e.haptic);
    else
        updateRumble(true);
}

bool SdlSystem::gamepadEffectPlaying(int effect) {
    if (!_controller || effect < 0 || size_t(effect) >= _controller->effects.size())
        return false;
    Controller::Effect &e = _controller->effects[size_t(effect)];
    if (!e.used || !e.playing)
        return false;
    const int64_t total = gamepadEffectMs(e.effect, e.iterations);
    if (total >= 0 && int64_t(SDL_GetTicks() - e.startMs) >= total)
        e.playing = false;
    return e.playing;
}

void SdlSystem::removeGamepadEffect(int effect) {
    if (!_controller || effect < 0 || size_t(effect) >= _controller->effects.size())
        return;
    Controller &c = *_controller;
    stopGamepadEffect(effect);
    if (c.effects[size_t(effect)].haptic >= 0)
        SDL_DestroyHapticEffect(c.haptic, c.effects[size_t(effect)].haptic);
    c.effects[size_t(effect)] = {};
}

} // namespace reluva
