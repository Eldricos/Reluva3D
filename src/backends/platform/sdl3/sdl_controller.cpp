// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Game controllers for SdlSystem: the first pad connected (SDL's gamepads),
// or else the first racing wheel (a joystick SDL knows as one), or else the
// first joystick with forces; and the forces they're to give: a wheel's
// motor or a joystick's through SDL's haptics, a pad's rumble otherwise;
// and a second, another pad or else a wheel, for a second player's
// joystick, its pedals found as they rest, with forces of its own.

#include "backends/platform/sdl3/sdl_controller.h"
#include "common/input_actions.h"

#include <algorithm>
#include <cmath>
#include <map>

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

// Release unused slots and discard failed effects rather than retaining stale force.
void discard(SDL_Haptic *haptic, int &id) {
    if (id < 0)
        return;
    SDL_StopHapticEffect(haptic, id);
    SDL_DestroyHapticEffect(haptic, id);
    id = -1;
}

bool apply(SDL_Haptic *haptic, int &id, const SDL_HapticEffect &e, bool active) {
    if (!active) {
        discard(haptic, id);
        return true;
    }
    if (id >= 0) {
        if (SDL_UpdateHapticEffect(haptic, id, &e))
            return true;
        discard(haptic, id);
    }
    id = SDL_CreateHapticEffect(haptic, &e);
    if (id >= 0 && SDL_RunHapticEffect(haptic, id, 1))
        return true;
    discard(haptic, id);
    return false;
}

// Report repeated driver errors once per open, without flooding the game log.
void forceWarning(uint32_t &reported, uint32_t bit, const std::string &device, const char *message) {
    if (reported & bit)
        return;
    reported |= bit;
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Controller %s: %s (%s)", device.c_str(), message, SDL_GetError());
}

// A pad's sticks, triggers, buttons and name, in GamepadState's layout.
void readPad(SDL_Gamepad *pad, GamepadState &out) {
    const SDL_GamepadAxis axes[6] = {SDL_GAMEPAD_AXIS_LEFTX,        SDL_GAMEPAD_AXIS_LEFTY,
                                     SDL_GAMEPAD_AXIS_RIGHTX,       SDL_GAMEPAD_AXIS_RIGHTY,
                                     SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
    for (int i = 0; i < 6; ++i)
        out.axes[i] = std::max(-1.0f, float(SDL_GetGamepadAxis(pad, axes[i])) / 32767.0f);
    const SDL_GamepadButton buttons[kPadButtons] = {
        SDL_GAMEPAD_BUTTON_SOUTH,         SDL_GAMEPAD_BUTTON_EAST,           SDL_GAMEPAD_BUTTON_WEST,
        SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_BACK,           SDL_GAMEPAD_BUTTON_GUIDE,
        SDL_GAMEPAD_BUTTON_START,         SDL_GAMEPAD_BUTTON_LEFT_STICK,     SDL_GAMEPAD_BUTTON_RIGHT_STICK,
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_DPAD_UP,
        SDL_GAMEPAD_BUTTON_DPAD_DOWN,     SDL_GAMEPAD_BUTTON_DPAD_LEFT,      SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
    for (int i = 0; i < kPadButtons; ++i)
        if (SDL_GetGamepadButton(pad, buttons[i]))
            out.buttons |= 1u << i;
    if (const char *name = SDL_GetGamepadName(pad))
        out.name = name;
}

// SDL instance IDs change on reconnect. Prefer GUID plus name and an ordinal
// for identical models; do not silently assign the same device to two players.
struct DeviceChoice {
    SDL_JoystickID id;
    std::string key;
    std::string label;
    bool pad;
    bool primary;
    bool forces = false; // a joystick with forces, neither pad nor wheel
};

std::vector<DeviceChoice> devices(bool includeAuxiliary = false) {
    std::vector<DeviceChoice> result;
    // Preserve ordinals of still-connected instances, even when an earlier
    // identical controller is unplugged. Keep reservations for the process
    // lifetime: SDL instance IDs are unique until SDL shuts down.
    static std::map<SDL_JoystickID, std::pair<std::string, size_t>> identities;
    int count = 0;
    if (auto *ids = SDL_GetJoysticks(&count)) {
        for (int i = 0; i < count; ++i) {
            const bool pad = SDL_IsGamepad(ids[i]);
            const bool wheel = SDL_GetJoystickTypeForID(ids[i]) == SDL_JOYSTICK_TYPE_WHEEL;
            bool primary = pad || wheel;
            bool forces = false;
            // Enumerate all devices before filtering so the same instance has
            // the same identity in the launcher, monitor and runtime.
            char guid[33]{};
            SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]), guid, sizeof(guid));
            const char *raw = SDL_GetJoystickNameForID(ids[i]);
            const std::string label = raw ? raw : "Controller";
            std::string prefix = std::string(guid) + ":";
            // Serial numbers survive reconnects when the device exposes one.
            if (auto *joystick = SDL_OpenJoystick(ids[i])) {
                // A joystick with forces, as older games' force feedback
                // was made for, is a player's device too.
                forces = !pad && !wheel && SDL_IsJoystickHaptic(joystick);
                primary |= forces;
                const char *identity = SDL_GetJoystickSerial(joystick);
                const bool serial = identity && *identity;
                if (!serial)
                    identity = SDL_GetJoystickPath(joystick);
                if (identity && *identity) {
                    static constexpr char kHex[] = "0123456789abcdef";
                    prefix += serial ? "serial-" : "path-";
                    for (const unsigned char c : std::string(identity)) {
                        prefix += kHex[c >> 4];
                        prefix += kHex[c & 15];
                    }
                    prefix += ":";
                }
                SDL_CloseJoystick(joystick);
            }
            auto known = identities.find(ids[i]);
            if (known == identities.end() || known->second.first != prefix) {
                // Reuse an absent ordinal only if no live instance owns it.
                // This preserves stable serial/path keys on reconnect.
                size_t ordinal = 0;
                for (;; ++ordinal) {
                    bool occupied = false;
                    for (int k = 0; k < count; ++k) {
                        if (ids[k] == ids[i])
                            continue;
                        const auto live = identities.find(ids[k]);
                        if (live != identities.end() && live->second.first == prefix &&
                            live->second.second == ordinal) {
                            occupied = true;
                            break;
                        }
                    }
                    if (!occupied)
                        break;
                }
                identities[ids[i]] = {prefix, ordinal};
                known = identities.find(ids[i]);
            }
            const auto ordinal = known->second.second;
            result.push_back({ids[i], prefix + std::to_string(ordinal),
                              label + " (" + std::to_string(ordinal + 1) + ")" + (primary ? "" : " [auxiliary]"), pad,
                              primary, forces});
        }
        // Disconnected instance IDs are no longer needed.
        for (auto it = identities.begin(); it != identities.end();) {
            if (std::find(ids, ids + count, it->first) == ids + count)
                it = identities.erase(it);
            else
                ++it;
        }
        SDL_free(ids);
    }
    if (!includeAuxiliary)
        result.erase(std::remove_if(result.begin(), result.end(), [](const auto &d) { return !d.primary; }),
                     result.end());
    // Pads first, then wheels, then joysticks with forces.
    const auto rank = [](const DeviceChoice &d) { return d.pad ? 0 : d.forces ? 2 : 1; };
    std::stable_sort(result.begin(), result.end(), [&](const auto &a, const auto &b) { return rank(a) < rank(b); });
    return result;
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

std::vector<std::pair<std::string, std::string>> SdlSystem::controllerDevices(bool includeAuxiliary) {
    std::vector<std::pair<std::string, std::string>> result;
    for (const auto &d : devices(includeAuxiliary))
        result.emplace_back(d.key, d.label);
    return result;
}

std::vector<std::pair<std::string, std::string>>
SdlSystem::primaryBindingAliases(const std::string &device, int player, const settings::ControllerProfile &p,
                                 const settings::PedalProfile &auxiliary) {
    input::BindingAliases aliases;
    if (player < 0 || player > 1 || device.empty() || device == "auto" || device == "disabled")
        return aliases;
    const std::string suffix = player ? "2:" : ":";
    const std::string axis = "axis" + suffix;
    const std::string rawAxis = "physicalaxis" + suffix;
    const std::string pad = "pad" + suffix;
    const std::string rawButton = "physical" + suffix;
    const std::string names[kPadButtons] = {"GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp",
                                            "GamepadBack",     "GamepadGuide",     "GamepadStart",    "GamepadL3",
                                            "GamepadR3",       "GamepadL1",        "GamepadR1",       "GamepadDpadUp",
                                            "GamepadDpadDown", "GamepadDpadLeft",  "GamepadDpadRight"};
    const SDL_GamepadButton buttons[kPadButtons] = {
        SDL_GAMEPAD_BUTTON_SOUTH,         SDL_GAMEPAD_BUTTON_EAST,           SDL_GAMEPAD_BUTTON_WEST,
        SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_BACK,           SDL_GAMEPAD_BUTTON_GUIDE,
        SDL_GAMEPAD_BUTTON_START,         SDL_GAMEPAD_BUTTON_LEFT_STICK,     SDL_GAMEPAD_BUTTON_RIGHT_STICK,
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_DPAD_UP,
        SDL_GAMEPAD_BUTTON_DPAD_DOWN,     SDL_GAMEPAD_BUTTON_DPAD_LEFT,      SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
    const SDL_GamepadAxis axes[6] = {SDL_GAMEPAD_AXIS_LEFTX,        SDL_GAMEPAD_AXIS_LEFTY,
                                     SDL_GAMEPAD_AXIS_RIGHTX,       SDL_GAMEPAD_AXIS_RIGHTY,
                                     SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
    for (const auto &d : devices()) {
        if (d.key != device)
            continue;
        const bool wheel = SDL_GetJoystickTypeForID(d.id) == SDL_JOYSTICK_TYPE_WHEEL;
        const bool rawWheel = !d.pad || (wheel && (p.acceleratorCalibrated || p.brakeCalibrated || p.clutchCalibrated ||
                                                   p.combinedPedals || p.acceleratorAxis >= 0 || p.brakeAxis >= 0));
        if (rawWheel) {
            auto *j = SDL_OpenJoystick(d.id);
            if (!j)
                break;
            for (int i = 0; i < std::min(SDL_GetNumJoystickButtons(j), int(kPadUp)); ++i)
                aliases.emplace_back(pad + names[i], rawButton + std::to_string(i));
            const int count = SDL_GetNumJoystickAxes(j);
            if (p.steeringAxis >= 0 && p.steeringAxis < count) {
                // A shifted centre may cross raw zero on either side.
                input::addPedalAliases(aliases, axis + "0+", rawAxis + std::to_string(p.steeringAxis), p.steeringCentre,
                                       p.invertSteering ? p.steeringLeft : p.steeringRight);
                input::addPedalAliases(aliases, axis + "0-", rawAxis + std::to_string(p.steeringAxis), p.steeringCentre,
                                       p.invertSteering ? p.steeringRight : p.steeringLeft);
            }
            const int indices[] = {p.acceleratorAxis, p.brakeAxis, p.clutchAxis};
            const bool calibrated[] = {p.acceleratorCalibrated, p.brakeCalibrated, p.clutchCalibrated};
            const float rest[] = {p.acceleratorRest, p.brakeRest, p.clutchRest};
            const float full[] = {p.acceleratorFull, p.brakeFull, p.clutchFull};
            const std::string standard[] = {axis + "5+", axis + "4+", player ? "clutch:2" : "clutch:1"};
            for (int i = 0; i < 3; ++i)
                if (auxiliary.axis[i] < 0 && calibrated[i] && indices[i] >= 0 && indices[i] < count)
                    input::addPedalAliases(aliases, standard[i], rawAxis + std::to_string(indices[i]), rest[i],
                                           full[i]);
            SDL_CloseJoystick(j);
        } else if (auto *gamepad = SDL_OpenGamepad(d.id)) {
            int count = 0;
            auto **bindings = SDL_GetGamepadBindings(gamepad, &count);
            const auto normalized = [](int value) { return value / (value < 0 ? 32768.0f : 32767.0f); };
            if (bindings) {
                for (int i = 0; i < count; ++i) {
                    const auto &b = *bindings[i];
                    if (b.output_type == SDL_GAMEPAD_BINDTYPE_BUTTON && b.input_type == SDL_GAMEPAD_BINDTYPE_BUTTON) {
                        for (int n = 0; n < kPadButtons; ++n)
                            if (b.output.button == buttons[n] && b.input.button >= 0 && b.input.button < 32)
                                aliases.emplace_back(pad + names[n], rawButton + std::to_string(b.input.button));
                    } else if (b.output_type == SDL_GAMEPAD_BINDTYPE_BUTTON &&
                               b.input_type == SDL_GAMEPAD_BINDTYPE_AXIS) {
                        for (int n = 0; n < kPadButtons; ++n)
                            if (b.output.button == buttons[n] && b.input.axis.axis >= 0 && b.input.axis.axis < 32)
                                input::addPedalAliases(
                                    aliases, pad + names[n], rawAxis + std::to_string(b.input.axis.axis),
                                    normalized(b.input.axis.axis_min), normalized(b.input.axis.axis_max));
                    } else if (b.output_type == SDL_GAMEPAD_BINDTYPE_AXIS &&
                               b.input_type == SDL_GAMEPAD_BINDTYPE_BUTTON) {
                        for (int n = 0; n < 6; ++n)
                            if (b.output.axis.axis == axes[n] && b.input.button >= 0 && b.input.button < 32 &&
                                !(n == 5 && auxiliary.axis[0] >= 0) && !(n == 4 && auxiliary.axis[1] >= 0)) {
                                // A button maps to the non-rest output endpoint.
                                const bool invert = !wheel && ((n == 1 && p.invertLeftY) || (n == 3 && p.invertRightY));
                                const int endpoint = b.output.axis.axis_max;
                                if (endpoint != 0)
                                    aliases.emplace_back(axis + std::to_string(n) +
                                                             ((endpoint > 0) != invert ? "+" : "-"),
                                                         rawButton + std::to_string(b.input.button));
                            }
                    } else if (b.output_type == SDL_GAMEPAD_BINDTYPE_AXIS &&
                               b.input_type == SDL_GAMEPAD_BINDTYPE_AXIS) {
                        for (int n = 0; n < 6; ++n) {
                            if (b.output.axis.axis != axes[n] || b.input.axis.axis < 0 || b.input.axis.axis >= 32 ||
                                (n == 5 && auxiliary.axis[0] >= 0) || (n == 4 && auxiliary.axis[1] >= 0))
                                continue;
                            const bool invert = wheel ? n == 0 && p.invertSteering
                                                      : (n == 1 && p.invertLeftY) || (n == 3 && p.invertRightY);
                            // A wheel using SDL's gamepad layout still applies its
                            // steering centre calibration to the standardized X axis.
                            if (wheel && n == 0 && p.steeringCentre != 0) {
                                aliases.emplace_back(axis + std::to_string(n),
                                                     rawAxis + std::to_string(b.input.axis.axis));
                            } else {
                                const float sign = invert ? -1.0f : 1.0f;
                                input::addAxisAliases(
                                    aliases, axis + std::to_string(n), rawAxis + std::to_string(b.input.axis.axis),
                                    normalized(b.input.axis.axis_min), normalized(b.input.axis.axis_max),
                                    sign * normalized(b.output.axis.axis_min),
                                    sign * normalized(b.output.axis.axis_max));
                            }
                        }
                    }
                }
                SDL_free(bindings);
            }
            SDL_CloseGamepad(gamepad);
        }
        break;
    }
    return aliases;
}

void SdlSystem::closeRawJoystick() {
    if (_joystick)
        SDL_CloseJoystick(_joystick);
    _joystick = nullptr;
    _joystickId = 0;
    _rawJoystickArmed = false;
}

bool SdlSystem::controllerInputAllowed() const {
    return !_manualPaused && !_focusPaused && !_focusLostPending && !_controllerFocusLost && !_modalRecovery &&
           (!_window || (SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS));
}

void SdlSystem::armRawJoystick() {
    if (!_joystick || _rawJoystickArmed || !SDL_JoystickConnected(_joystick) || !controllerInputAllowed())
        return;
    // Raw axes may rest at either endpoint (pedals) or at a calibrated
    // offset. Do not assume zero is neutral on an arbitrary legacy device.
    for (int i = 0; i < SDL_GetNumJoystickButtons(_joystick); ++i)
        if (SDL_GetJoystickButton(_joystick, i))
            return;
    for (int i = 0; i < SDL_GetNumJoystickHats(_joystick); ++i)
        if (SDL_GetJoystickHat(_joystick, i) != SDL_HAT_CENTERED)
            return;
    // SDL's mapped gamepad axes have known neutral positions, including
    // triggers whose underlying raw axis may rest at an endpoint.
    if (SDL_GetJoystickType(_joystick) == SDL_JOYSTICK_TYPE_WHEEL) {
        const auto &p = _controllerProfile[0];
        const int count = SDL_GetNumJoystickAxes(_joystick);
        const auto atRest = [&](int axis, float rest, float travel) {
            if (axis < 0 || axis >= count)
                return true; // No known physical axis to check.
            const int raw = SDL_GetJoystickAxis(_joystick, axis);
            const float value = raw / (raw < 0 ? 32768.0f : 32767.0f);
            return std::abs(value - rest) <= .15f * std::abs(travel);
        };
        if (!atRest(p.steeringAxis, p.steeringCentre,
                    std::min(p.steeringCentre - p.steeringLeft, p.steeringRight - p.steeringCentre)) ||
            (p.acceleratorCalibrated &&
             !atRest(p.acceleratorAxis, p.acceleratorRest, p.acceleratorFull - p.acceleratorRest)) ||
            (p.brakeCalibrated && !atRest(p.brakeAxis, p.brakeRest, p.brakeFull - p.brakeRest)) ||
            (p.clutchCalibrated && !atRest(p.clutchAxis, p.clutchRest, p.clutchFull - p.clutchRest)))
            return;
    } else if (SDL_IsGamepad(_joystickId)) {
        auto *pad = SDL_OpenGamepad(_joystickId);
        if (!pad)
            return;
        bool neutral = true;
        for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i)
            neutral &= std::abs(int(SDL_GetGamepadAxis(pad, SDL_GamepadAxis(i)))) <= 4915;
        SDL_CloseGamepad(pad);
        if (!neutral)
            return;
    }
    _rawJoystickArmed = true;
}

void SdlSystem::openRawJoystick() {
    if (_joystick || !_rawJoystickEvents || _controllerDevice[0] == "disabled")
        return;
    const auto &assigned = _controllerDevice[0];
    const bool automatic = assigned.empty() || assigned == "auto";
    auto choices = devices(true);
    if (automatic && !_lastAutomaticDevice[0].empty())
        std::stable_partition(choices.begin(), choices.end(),
                              [&](const auto &d) { return d.key == _lastAutomaticDevice[0]; });
    // Respect the active primary device if polling has already selected it.
    if (automatic && _controller && _controller->connected()) {
        const auto id = SDL_GetJoystickID(_controller->joystick());
        std::stable_partition(choices.begin(), choices.end(), [&](const auto &d) { return d.id == id; });
    }
    for (const auto &d : choices) {
        if (!automatic && d.key != assigned)
            continue;
        if (d.key == _controllerDevice[1])
            continue;
        if (_second && _second->connected() && SDL_GetJoystickID(_second->joystick()) == d.id)
            continue;
        bool auxiliary = false;
        for (const auto &player : _auxiliaryDevice)
            for (const auto &key : player)
                auxiliary |= key == d.key;
        if (auxiliary)
            continue;
        if ((_joystick = SDL_OpenJoystick(d.id))) {
            _joystickId = d.id;
            if (automatic)
                _lastAutomaticDevice[0] = d.key;
            break;
        }
    }
}

void SdlSystem::setAutomaticDevicePreference(int player, const std::string &key) {
    if (player < 0 || player > 1)
        return;
    if (!_controllerDevice[player].empty() && _controllerDevice[player] != "auto")
        return;
    if (_lastAutomaticDevice[player] == key)
        return;
    _lastAutomaticDevice[player] = key;
    // A changed preference must not leave an already-open automatic
    // selection or its queued events in place.
    invalidateNormalizedEvents(player);
    if (player == 0) {
        closePrimary();
        if (_joystick) {
            Event release{};
            release.type = EventType::kJoyRemoved;
            _controllerEvents.push_back(release);
            closeRawJoystick();
        }
    } else {
        closeSecond();
    }
}

std::string SdlSystem::automaticDevicePreference(int player) const {
    if (player < 0 || player > 1 || (!_controllerDevice[player].empty() && _controllerDevice[player] != "auto"))
        return {};
    return _lastAutomaticDevice[player];
}

void SdlSystem::filterControllerSample(int player, GamepadState &out) {
    const bool active = controllerInputAllowed();
    _analogueFilter[player].update(out, _controllerProfile[player].analogueSmoothing, SDL_GetTicks(), active);
}

void SdlSystem::invalidateNormalizedEvents(int player) {
    if (_rawJoystickEvents)
        return;
    const bool connected = _eventPadConnected[player];
    bool pendingRemoval = false;
    _controllerEvents.erase(std::remove_if(_controllerEvents.begin(), _controllerEvents.end(),
                                           [&](const Event &ev) {
                                               if (ev.joyPlayer != player)
                                                   return false;
                                               pendingRemoval |= ev.type == EventType::kJoyRemoved;
                                               return true;
                                           }),
                            _controllerEvents.end());
    _eventPad[player] = {};
    _eventPadConnected[player] = false;
    if (connected || pendingRemoval) {
        Event release{};
        release.type = EventType::kJoyRemoved;
        release.joyPlayer = player;
        _controllerEvents.push_back(release);
    }
}

void SdlSystem::setControllerProfile(int player, const settings::ControllerProfile &profile, std::string device) {
    if (player < 0 || player > 1)
        return;
    const int other = 1 - player;
    const auto *otherController = other == 0 ? _controller.get() : _second.get();
    const bool explicitDevice = !device.empty() && device != "auto" && device != "disabled";
    // An explicit reassignment may claim the other player's current device.
    // Only in that case must its open controller be retired as well.
    const auto assigned = [](const std::string &key) { return !key.empty() && key != "auto" && key != "disabled"; };
    const auto &oldDevice = _controllerDevice[player];
    const auto &otherDevice = _controllerDevice[other];
    const bool duplicateChanged = assigned(otherDevice) && ((explicitDevice && otherDevice == device) ||
                                                            (assigned(oldDevice) && otherDevice == oldDevice));
    const bool affectsOther = duplicateChanged || (explicitDevice && otherController && otherController->connected() &&
                                                   otherController->deviceKey == device);
    invalidateNormalizedEvents(player);
    if (player == 0)
        closePrimary();
    else
        closeSecond();
    if (affectsOther) {
        invalidateNormalizedEvents(other);
        if (other == 0)
            closePrimary();
        else
            closeSecond();
    }
    // Player two can also claim a legacy raw source not open for polling.
    bool affectsRaw = player == 0;
    if (!affectsRaw && explicitDevice && _joystick)
        for (const auto &choice : devices(true))
            if (choice.id == _joystickId && choice.key == device)
                affectsRaw = true;
    if (affectsRaw) {
        if (_joystick) {
            Event release{};
            release.type = EventType::kJoyRemoved;
            _controllerEvents.push_back(release);
        }
        closeRawJoystick();
    }
    if (_controllerDevice[player] != device) {
        for (int index = 0; index < 2; ++index) {
            for (int role = 0; role < 2; ++role) {
                const auto &key = _auxiliaryDevice[index][role];
                if (!assigned(key) || (key != oldDevice && key != device))
                    continue;
                invalidateNormalizedEvents(index);
                auto &joystick = _auxiliaryJoystick[index][role];
                if (joystick)
                    SDL_CloseJoystick(joystick);
                joystick = nullptr;
                _auxiliaryArmed[index][role] = false;
                _analogueFilter[index].reset();
            }
        }
        _lastAutomaticDevice[player].clear();
    }
    _analogueFilter[player].reset();
    _controllerProfile[player] = profile;
    _controllerDevice[player] = std::move(device);
    setWheelPedals(player, profile.acceleratorAxis, profile.brakeAxis);
}

// A controller's state: a pad's, or a wheel's by its axes.
bool SdlSystem::inspectController(const std::string &device, std::vector<float> &axes, uint32_t &buttons,
                                  uint64_t *instance) {
    axes.clear();
    buttons = 0;
    if (instance)
        *instance = 0;
    for (const auto &d : devices(true)) {
        if (d.key != device)
            continue;
        auto *j = SDL_OpenJoystick(d.id);
        if (!j)
            return false;
        SDL_UpdateJoysticks();
        for (int i = 0; i < std::min(32, SDL_GetNumJoystickAxes(j)); ++i)
            axes.push_back(std::clamp(SDL_GetJoystickAxis(j, i) / 32767.0f, -1.0f, 1.0f));
        for (int i = 0; i < std::min(32, SDL_GetNumJoystickButtons(j)); ++i)
            if (SDL_GetJoystickButton(j, i))
                buttons |= 1u << i;
        const bool connected = SDL_JoystickConnected(j);
        if (connected && instance)
            *instance = d.id;
        SDL_CloseJoystick(j);
        if (!connected) {
            axes.clear();
            buttons = 0;
        }
        return connected;
    }
    return false;
}

bool SdlSystem::previewController(const std::string &device, const settings::ControllerProfile &profile,
                                  GamepadState &out, ControllerPreview &history) {
    out = {};
    for (const auto &d : devices()) {
        if (d.key != device)
            continue;
        Controller preview;
        if (d.pad)
            preview.gamepad = SDL_OpenGamepad(d.id);
        else
            preview.wheel = SDL_OpenJoystick(d.id);
        if (!preview.connected()) {
            if (preview.gamepad)
                SDL_CloseGamepad(preview.gamepad);
            if (preview.wheel)
                SDL_CloseJoystick(preview.wheel);
            history = {};
            return false;
        }
        preview.isWheel = preview.wheel || SDL_GetJoystickType(preview.joystick()) == SDL_JOYSTICK_TYPE_WHEEL;
        preview.accelerator = profile.acceleratorAxis;
        preview.brake = profile.brakeAxis;
        out.wheel = preview.isWheel;
        SDL_UpdateJoysticks();
        const int axisCount = SDL_GetNumJoystickAxes(preview.joystick());
        if (history.key != device || history.instance != d.id || history.axisCount != axisCount ||
            history.steering != profile.steeringAxis || history.accelerator != profile.acceleratorAxis ||
            history.brake != profile.brakeAxis || history.clutch != profile.clutchAxis) {
            history = {};
            history.key = device;
            history.instance = d.id;
            history.axisCount = axisCount;
            history.steering = profile.steeringAxis;
            history.accelerator = profile.acceleratorAxis;
            history.brake = profile.brakeAxis;
            history.clutch = profile.clutchAxis;
        }
        std::copy_n(history.rest, 32, preview.rest);
        std::copy_n(history.pedalAxis, 2, preview.pedalAxis);
        readState(preview, out, profile);
        std::copy_n(preview.rest, 32, history.rest);
        std::copy_n(preview.pedalAxis, 2, history.pedalAxis);
        out.deviceInstance = d.id;
        out.inputReady = true; // Preview only; runtime neutral arming is not simulated.
        history.uncalibrated = out;
        settings::calibrateController(out, profile);
        const bool connected = preview.connected();
        if (preview.gamepad)
            SDL_CloseGamepad(preview.gamepad);
        if (preview.wheel)
            SDL_CloseJoystick(preview.wheel);
        if (!connected) {
            out = {};
            history = {};
        }
        return connected;
    }
    history = {};
    return false;
}

SdlSystem::ForceCapabilities SdlSystem::inspectForceCapabilities(const std::string &device) {
    ForceCapabilities result;
    for (const auto &d : devices()) {
        if (d.key != device)
            continue;
        SDL_Gamepad *pad = d.pad ? SDL_OpenGamepad(d.id) : nullptr;
        SDL_Joystick *joystick = pad ? SDL_GetGamepadJoystick(pad) : SDL_OpenJoystick(d.id);
        if (joystick && SDL_JoystickConnected(joystick)) {
            result.connected = true;
            result.rumble = pad && SDL_GetBooleanProperty(SDL_GetGamepadProperties(pad),
                                                          SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
            if (SDL_IsJoystickHaptic(joystick) &&
                (SDL_WasInit(SDL_INIT_HAPTIC) || SDL_InitSubSystem(SDL_INIT_HAPTIC))) {
                if (auto *haptic = SDL_OpenHapticFromJoystick(joystick)) {
                    result.haptic = true;
                    const auto features = SDL_GetHapticFeatures(haptic);
                    result.constant = (features & SDL_HAPTIC_CONSTANT) != 0;
                    result.spring = (features & SDL_HAPTIC_SPRING) != 0;
                    result.damper = (features & SDL_HAPTIC_DAMPER) != 0;
                    result.sine = (features & SDL_HAPTIC_SINE) != 0;
                    result.square = (features & SDL_HAPTIC_SQUARE) != 0;
                    result.autoCentre = (features & SDL_HAPTIC_AUTOCENTER) != 0;
                    result.gain = (features & SDL_HAPTIC_GAIN) != 0;
                    result.effectSlots = std::max(0, SDL_GetMaxHapticEffects(haptic));
                    SDL_CloseHaptic(haptic);
                } else
                    result.inspectionError = SDL_GetError();
            } else if (SDL_IsJoystickHaptic(joystick))
                result.inspectionError = SDL_GetError();
        } else
            result.inspectionError = SDL_GetError();
        if (pad)
            SDL_CloseGamepad(pad);
        else if (joystick)
            SDL_CloseJoystick(joystick);
        return result;
    }
    return result;
}

std::string SdlSystem::startForceTest(const std::string &device, const settings::ControllerProfile &profile) {
    stopForceTest();
    if (!_window || !(SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS))
        return "The launcher must have input focus.";
    if (_controller || _second)
        return "Gameplay controllers are already open.";
    for (const auto &d : devices()) {
        if (d.key != device)
            continue;
        auto test = std::make_unique<Controller>();
        test->deviceKey = device;
        if (d.pad)
            test->gamepad = SDL_OpenGamepad(d.id);
        else
            test->wheel = SDL_OpenJoystick(d.id);
        if (!test->connected()) {
            closeDevices(*test);
            return "Controller unavailable.";
        }
        test->isWheel = test->wheel || SDL_GetJoystickType(test->joystick()) == SDL_JOYSTICK_TYPE_WHEEL;
        test->accelerator = profile.acceleratorAxis;
        test->brake = profile.brakeAxis;
        GamepadState sample;
        sample.wheel = test->isWheel;
        SDL_UpdateJoysticks();
        readState(*test, sample, profile);
        settings::calibrateController(sample, profile);
        if (!settings::controllerNeutralForArming(sample)) {
            closeDevices(*test);
            return "Release buttons and return controls to neutral before testing.";
        }
        constexpr uint32_t kDuration = 250;
        GamepadForce request;
        request.vibration = .10f;
        request.vibrationPeriodMs = 40;
        const auto force = settings::calibrateForce(request, profile, test->isWheel);
        if (force.vibration <= 0) {
            closeDevices(*test);
            return "Vibration strength is disabled in this profile.";
        }
        openForces(*test);
        bool started = false;
        if (test->haptic && (test->features & SDL_HAPTIC_SINE)) {
            SDL_HapticEffect effect = effectOf(SDL_HAPTIC_SINE);
            effect.periodic.length = kDuration;
            effect.periodic.period = 40;
            effect.periodic.magnitude = level(force.vibration);
            test->periodic = SDL_CreateHapticEffect(test->haptic, &effect);
            if (test->periodic >= 0)
                started = SDL_RunHapticEffect(test->haptic, test->periodic, 1);
        } else if (!test->isWheel && test->rumble) {
            const auto magnitude = uint16_t(std::lround(force.vibration * 65535));
            started = SDL_RumbleGamepad(test->gamepad, magnitude, magnitude, kDuration);
        }
        if (!started && !test->isWheel && test->rumble) {
            const auto magnitude = uint16_t(std::lround(force.vibration * 65535));
            started = SDL_RumbleGamepad(test->gamepad, magnitude, magnitude, kDuration);
        }
        if (!started) {
            const std::string error = SDL_GetError();
            closeDevices(*test);
            retainForceReport(*test);
            return "No supported diagnostic pulse could be started: " + error;
        }
        _forceTestDeadline = SDL_GetTicks() + kDuration;
        _forceTest = std::move(test);
        _forceReports[device].testStatus = "Diagnostic pulse running.";
        return {};
    }
    return "Selected device is not connected.";
}

void SdlSystem::retainForceReport(const Controller &controller) {
    if (!controller.deviceKey.empty())
        _forceReports[controller.deviceKey].warnings |= controller.forceWarnings;
}

SdlSystem::ForceReport SdlSystem::forceReport(const std::string &device) const {
    const auto it = _forceReports.find(device);
    ForceReport report = it == _forceReports.end() ? ForceReport{} : it->second;
    const auto now = SDL_GetTicks();
    for (const auto *controller : {_controller.get(), _second.get(), _forceTest.get()}) {
        if (!controller || controller->deviceKey != device)
            continue;
        report.warnings |= controller->forceWarnings;
        if (!controller->connected())
            continue;
        report.liveHandle = true;
        report.hapticOpen |= controller->haptic != nullptr;
        report.rumbleStopPending |= controller->rumbleStopPending;
        const bool diagnostic = controller == _forceTest.get();
        report.diagnosticHandle |= diagnostic;
        if (controller->hapticOpenPending) {
            report.hapticPending = true;
            report.retrySuspended |= diagnostic || !controller->inputArmed || !controllerInputAllowed();
            const auto delay = controller->hapticReopenAfter > now ? controller->hapticReopenAfter - now : 0;
            report.hapticRetryMs =
                std::max(report.hapticRetryMs, std::max(delay, controller->hapticOpenRetry.remaining(now)));
        }
        for (int i = 0; i < 6; ++i)
            report.channelRetryMs[i] = std::max(report.channelRetryMs[i], controller->forceRetry[i].remaining(now));
    }
    return report;
}

void SdlSystem::clearForceReport(const std::string &device) {
    _forceReports.erase(device);
}

void SdlSystem::stopForceTest() {
    if (_forceTest) {
        const auto key = _forceTest->deviceKey;
        closeDevices(*_forceTest);
        retainForceReport(*_forceTest);
        _forceReports[key].testStatus = "Diagnostic pulse stopped (stop command requested).";
        _forceTest.reset();
    }
    _forceTestDeadline = 0;
}

void SdlSystem::updateForceTest() {
    if (!_forceTest)
        return;
    const auto key = _forceTest->deviceKey;
    const char *reason = !_forceTest->connected() ? "Diagnostic ended: device disconnected."
                         : !_window || !(SDL_GetWindowFlags(_window) & SDL_WINDOW_INPUT_FOCUS)
                             ? "Diagnostic ended: focus lost."
                         : SDL_GetTicks() >= _forceTestDeadline ? "Diagnostic pulse duration elapsed."
                                                                : nullptr;
    if (reason) {
        stopForceTest();
        _forceReports[key].testStatus = reason;
    }
}

std::string SdlSystem::identifyController() {
    std::string found;
    for (const auto &d : devices()) {
        std::vector<float> axes;
        uint32_t buttons = 0;
        if (inspectController(d.key, axes, buttons) && buttons) {
            if (!found.empty())
                return {};
            found = d.key;
        }
    }
    return found;
}

void SdlSystem::closeAuxiliary() {
    for (int player = 0; player < 2; ++player)
        for (int role = 0; role < 2; ++role) {
            auto &joystick = _auxiliaryJoystick[player][role];
            if (joystick)
                SDL_CloseJoystick(joystick);
            joystick = nullptr;
            _auxiliaryArmed[player][role] = false;
        }
}

void SdlSystem::setAuxiliaryDevices(int player, std::string pedals, std::string shifter,
                                    const settings::PedalProfile &calibration) {
    if (player < 0 || player > 1)
        return;
    const int other = 1 - player;
    const auto assigned = [](const std::string &key) { return !key.empty() && key != "auto" && key != "disabled"; };
    const bool pedalsChanged = pedals != _auxiliaryDevice[player][0];
    const bool shifterChanged = shifter != _auxiliaryDevice[player][1];
    const auto overlaps = [&](const std::string &key) {
        return assigned(key) && ((pedalsChanged && (key == pedals || key == _auxiliaryDevice[player][0])) ||
                                 (shifterChanged && (key == shifter || key == _auxiliaryDevice[player][1])));
    };
    // A newly introduced or removed duplicate affects the other player's
    // eligibility too, even if its auxiliary handle is currently closed.
    const bool affectsOther = overlaps(_auxiliaryDevice[other][0]) || overlaps(_auxiliaryDevice[other][1]);
    auto *ownPrimary = player == 0 ? _controller.get() : _second.get();
    const bool affectsOwnPrimary = ownPrimary && ownPrimary->connected() && overlaps(ownPrimary->deviceKey);
    const auto *otherPrimary = other == 0 ? _controller.get() : _second.get();
    const bool affectsOtherPrimary = otherPrimary && otherPrimary->connected() && overlaps(otherPrimary->deviceKey);
    bool affectsRaw = false;
    if (_joystick)
        for (const auto &choice : devices(true))
            if (choice.id == _joystickId && overlaps(choice.key))
                affectsRaw = true;
    if (affectsRaw) {
        Event release{};
        release.type = EventType::kJoyRemoved;
        _controllerEvents.push_back(release);
        closeRawJoystick();
    }
    for (int index = 0; index < 2; ++index) {
        if (index != player && !affectsOther)
            continue;
        invalidateNormalizedEvents(index);
        for (int role = 0; role < 2; ++role) {
            // Pedal calibration is reapplied to the owning pedal role;
            // an unaffected shifter must retain its physical held state.
            if (!(index == player && role == 0) && !(index == player && role == 1 && shifterChanged) &&
                !overlaps(_auxiliaryDevice[index][role]))
                continue;
            auto &joystick = _auxiliaryJoystick[index][role];
            if (joystick)
                SDL_CloseJoystick(joystick);
            joystick = nullptr;
            _auxiliaryArmed[index][role] = false;
        }
        _analogueFilter[index].reset();
    }
    _auxiliaryDevice[player][0] = std::move(pedals);
    _auxiliaryDevice[player][1] = std::move(shifter);
    _pedalProfile[player] = calibration;
    // Refresh calibration aliases without interrupting a healthy
    // primary's held controls or force feedback.
    if (affectsOwnPrimary) {
        if (player == 0)
            closePrimary();
        else
            closeSecond();
    } else if (ownPrimary && ownPrimary->connected()) {
        ownPrimary->bindingAliases =
            primaryBindingAliases(ownPrimary->deviceKey, player, _controllerProfile[player], _pedalProfile[player]);
    }
    if (affectsOtherPrimary) {
        invalidateNormalizedEvents(other);
        if (other == 0)
            closePrimary();
        else
            closeSecond();
    }
}

bool SdlSystem::readAuxiliary(int player, GamepadState &out) {
    out.pedals = {};
    out.shifter = {};
    // Use the actual runtime event mode, not an assumption based on the
    // game's name. Include these even when only auxiliary devices are open.
    if (!_rawJoystickEvents && player < _joystickEventPlayers)
        input::addNormalizedEventAliases(out.bindingAliases, player);
    if (!controllerInputAllowed()) {
        _auxiliaryArmed[player][0] = _auxiliaryArmed[player][1] = false;
        settings::calibrateAuxiliaryPedals(out, _pedalProfile[player], _controllerProfile[player]);
        return false;
    }
    bool connected = false;
    for (int role = 0; role < 2; ++role) {
        const auto &key = _auxiliaryDevice[player][role];
        auto &joystick = _auxiliaryJoystick[player][role];
        auto &armed = _auxiliaryArmed[player][role];
        auto &state = role == 0 ? out.pedals : out.shifter;
        int assignments = 0;
        for (const auto &devicesForPlayer : _auxiliaryDevice)
            for (const auto &device : devicesForPlayer)
                if (device == key)
                    ++assignments;
        const bool primaryClaim = key == _controllerDevice[0] || key == _controllerDevice[1];
        if (joystick && (!SDL_JoystickConnected(joystick) || assignments != 1 || primaryClaim)) {
            invalidateNormalizedEvents(player);
            _analogueFilter[player].reset();
            SDL_CloseJoystick(joystick);
            joystick = nullptr;
            armed = false;
        }
        if (key.empty() || key == "disabled" || key == "auto" || assignments != 1 || primaryClaim)
            continue;
        if (!joystick)
            for (const auto &device : devices(true))
                if ((!device.primary || device.forces) && device.key == key) {
                    joystick = SDL_OpenJoystick(device.id);
                    break;
                }
        if (!joystick || !SDL_JoystickConnected(joystick)) {
            armed = false;
            continue;
        }
        state.axisCount = std::clamp(SDL_GetNumJoystickAxes(joystick), 0, 32);
        for (int i = 0; i < state.axisCount; ++i)
            state.axes[i] = std::clamp(SDL_GetJoystickAxis(joystick, i) / 32767.0f, -1.0f, 1.0f);
        for (int i = 0; i < std::min(32, SDL_GetNumJoystickButtons(joystick)); ++i)
            if (SDL_GetJoystickButton(joystick, i))
                state.buttons |= 1u << i;
        state.connected = true;
        connected = true;
        state.deviceInstance = SDL_GetJoystickID(joystick);
        state.inputReady = armed;
        settings::armReconnectedAuxiliary(state, role == 0 ? &_pedalProfile[player] : nullptr, armed);
    }
    settings::calibrateAuxiliaryPedals(out, _pedalProfile[player], _controllerProfile[player]);
    if (out.pedals.connected) {
        const auto &profile = _pedalProfile[player];
        const std::string suffix = player ? "2:" : ":";
        const std::string standard[] = {"axis" + suffix + "5+", "axis" + suffix + "4+",
                                        player ? "clutch:2" : "clutch:1"};
        for (int i = 0; i < 3; ++i)
            if (profile.axis[i] >= 0 && profile.axis[i] < out.pedals.axisCount)
                input::addPedalAliases(out.bindingAliases, standard[i],
                                       "pedalaxis" + suffix + std::to_string(profile.axis[i]), profile.rest[i],
                                       profile.full[i]);
    }
    return connected;
}

void SdlSystem::readState(Controller &c, GamepadState &out, const settings::ControllerProfile &p) {
    if (auto *physical = c.joystick()) {
        for (int i = 0; i < std::min(32, SDL_GetNumJoystickAxes(physical)); ++i)
            out.physicalAxes[i] = std::clamp(SDL_GetJoystickAxis(physical, i) / 32767.0f, -1.0f, 1.0f);
        for (int i = 0; i < std::min(32, SDL_GetNumJoystickButtons(physical)); ++i)
            if (SDL_GetJoystickButton(physical, i))
                out.physicalButtons |= 1u << i;
    }
    if (c.gamepad && !c.isWheel) {
        readPad(c.gamepad, out);
        return;
    }
    if (c.gamepad && !p.acceleratorCalibrated && !p.brakeCalibrated && !p.clutchCalibrated && !p.combinedPedals &&
        p.acceleratorAxis < 0 && p.brakeAxis < 0) {
        readPad(c.gamepad, out);
        return;
    }
    // A wheel by its axes: steering as calibrated; the pedals as set, or
    // the first two after it found resting at an end (pressed, they move
    // to the other). Each pedal 0 up to 1 pressed.
    SDL_Joystick *j = c.joystick();
    const int axisCount = SDL_GetNumJoystickAxes(j);
    auto axis = [&](int i) { return i >= 0 && i < axisCount ? float(SDL_GetJoystickAxis(j, i)) / 32767.0f : 0.0f; };
    out.axes[0] = std::max(-1.0f, axis(p.steeringAxis));
    for (int i = 0; i < std::min(axisCount, 32); ++i)
        if (i != p.steeringAxis && c.rest[i] == 0 && std::fabs(axis(i)) > 0.9f)
            c.rest[i] = axis(i) > 0 ? 1.0f : -1.0f;
    const int chosen[2] = {c.accelerator, c.brake};
    for (int pedalIndex = 0; pedalIndex < 2; ++pedalIndex) {
        if (c.pedalAxis[pedalIndex] < 0) {
            if (chosen[pedalIndex] >= 0 && chosen[pedalIndex] != p.steeringAxis) {
                c.pedalAxis[pedalIndex] = chosen[pedalIndex];
            } else {
                const int other =
                    c.pedalAxis[1 - pedalIndex] >= 0 ? c.pedalAxis[1 - pedalIndex] : chosen[1 - pedalIndex];
                for (int i = 0; i < std::min(axisCount, 32); ++i)
                    if (i != other && i != p.steeringAxis && i != p.clutchAxis && c.rest[i] != 0) {
                        c.pedalAxis[pedalIndex] = i;
                        break;
                    }
            }
        }
        const int a = c.pedalAxis[pedalIndex];
        if (a < 0 || a >= axisCount || a >= 32 || a == p.steeringAxis || c.rest[a] == 0)
            continue;
        const float v = std::clamp(axis(a), -1.0f, 1.0f);
        out.axes[pedalIndex == 0 ? 5 : 4] = std::clamp((c.rest[a] - v) * c.rest[a] / 2, 0.0f, 1.0f);
    }
    auto pedal = [&](int index, float rest, float full) {
        if (index < 0 || index == p.steeringAxis || index >= axisCount || std::abs(full - rest) < .05f)
            return 0.0f;
        return std::clamp((axis(index) - rest) / (full - rest), 0.0f, 1.0f);
    };
    if (p.acceleratorCalibrated)
        out.axes[5] = pedal(p.acceleratorAxis, p.acceleratorRest, p.acceleratorFull);
    if (p.brakeCalibrated)
        out.axes[4] = pedal(p.brakeAxis, p.brakeRest, p.brakeFull);
    if (p.combinedPedals && p.acceleratorAxis >= 0 && p.acceleratorAxis != p.steeringAxis &&
        p.acceleratorAxis < axisCount) {
        const float v = axis(p.acceleratorAxis);
        out.axes[5] = std::max(0.0f, v);
        out.axes[4] = std::max(0.0f, -v);
        if (p.acceleratorCalibrated)
            out.axes[5] = pedal(p.acceleratorAxis, p.acceleratorRest, p.acceleratorFull);
        if (p.brakeCalibrated)
            out.axes[4] = pedal(p.acceleratorAxis, p.brakeRest, p.brakeFull);
    }
    if (p.clutchCalibrated)
        out.clutch = pedal(p.clutchAxis, p.clutchRest, p.clutchFull);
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
}

void SdlSystem::closeController() {
    closeSecond();
    closePrimary();
}

void SdlSystem::closePrimary() {
    _analogueFilter[0].reset();
    if (!_controller)
        return;
    Controller &c = *_controller;
    closeDevices(c);
    retainForceReport(c);
    const int accelerator = c.accelerator;
    const int brake = c.brake;
    _controller = std::make_unique<Controller>();
    _controller->accelerator =
        _controllerProfile[0].acceleratorAxis >= 0 ? _controllerProfile[0].acceleratorAxis : accelerator;
    _controller->brake = _controllerProfile[0].brakeAxis >= 0 ? _controllerProfile[0].brakeAxis : brake;
}

void SdlSystem::setWheelPedals(int accelerator, int brake) {
    if (!_controller)
        _controller = std::make_unique<Controller>();
    const int nextAccelerator =
        _controllerProfile[0].acceleratorAxis >= 0 ? _controllerProfile[0].acceleratorAxis : accelerator;
    const int nextBrake = _controllerProfile[0].brakeAxis >= 0 ? _controllerProfile[0].brakeAxis : brake;
    if (_controller->accelerator == nextAccelerator && _controller->brake == nextBrake)
        return;
    _controller->accelerator = nextAccelerator;
    _controller->brake = nextBrake;
    _controller->pedalAxis[0] = _controller->pedalAxis[1] = -1;
    _controller->inputArmed = false;
    stopForces(*_controller);
    invalidateNormalizedEvents(0);
    _analogueFilter[0].reset();
}

bool SdlSystem::ensurePrimaryController() {
    if (!_controller)
        _controller = std::make_unique<Controller>();
    if ((_controller->gamepad || _controller->wheel) && !_controller->connected()) {
        // Losing player one's device must not tear down a healthy player two.
        invalidateNormalizedEvents(0);
        closePrimary();
    }
    Controller &c = *_controller;
    if (!c.gamepad && !c.wheel) {
        auto choices = devices();
        const auto &preferred = _lastAutomaticDevice[0];
        if (!preferred.empty())
            std::stable_partition(choices.begin(), choices.end(), [&](const auto &d) { return d.key == preferred; });
        for (const auto &d : choices) {
            if (_controllerDevice[0] == "disabled")
                break;
            bool assignedAuxiliary = false;
            for (const auto &roles : _auxiliaryDevice)
                for (const auto &key : roles)
                    assignedAuxiliary |= key == d.key;
            if (assignedAuxiliary)
                continue;
            if (_second && _second->connected() && SDL_GetJoystickID(_second->joystick()) == d.id)
                continue;
            if (!_controllerDevice[0].empty() && _controllerDevice[0] != "auto" && d.key != _controllerDevice[0])
                continue;
            // A device explicitly assigned to both players is unavailable to either.
            if (d.key == _controllerDevice[1])
                continue;
            if ((_controllerDevice[0].empty() || _controllerDevice[0] == "auto") &&
                (_controllerDevice[1].empty() || _controllerDevice[1] == "auto") && d.key == _lastAutomaticDevice[1] &&
                d.key != preferred && std::any_of(choices.begin(), choices.end(), [&](const auto &other) {
                    return other.key != d.key && other.key != _controllerDevice[1];
                }))
                continue;
            if (d.pad)
                c.gamepad = SDL_OpenGamepad(d.id);
            else
                c.wheel = SDL_OpenJoystick(d.id);
            if (c.gamepad || c.wheel) {
                if (_controllerDevice[0].empty() || _controllerDevice[0] == "auto")
                    _lastAutomaticDevice[0] = d.key;
                c.deviceKey = d.key;
                c.bindingAliases = primaryBindingAliases(d.key, 0, _controllerProfile[0], _pedalProfile[0]);
                break;
            }
        }
        if (!c.gamepad && !c.wheel)
            return false;
        SDL_Joystick *j = c.joystick();
        c.isWheel = c.wheel || SDL_GetJoystickType(j) == SDL_JOYSTICK_TYPE_WHEEL;
        openForces(c);
        c.autoCentreGain = static_cast<int>(
            std::lround(100 * _controllerProfile[0].wheelAutoCentre * _controllerProfile[0].wheelForce));
        if (c.haptic && (c.features & SDL_HAPTIC_AUTOCENTER))
            SDL_SetHapticAutocenter(c.haptic, 0);
    }
    return true;
}

bool SdlSystem::readGamepad(GamepadState &out) {
    out = GamepadState{};
    if (!controllerInputAllowed()) {
        suspendControllerInput();
        return false;
    }
    if (!ensurePrimaryController()) {
        const bool connected = readAuxiliary(0, out);
        filterControllerSample(0, out);
        return connected;
    }
    Controller &c = *_controller;
    if (c.inputArmed)
        retryHapticOpen(c);
    out.bindingAliases = c.bindingAliases;
    out.wheel = c.isWheel;
    out.joystick = !c.gamepad && !c.isWheel;
    out.forceFeedback = (c.haptic && (c.features & (SDL_HAPTIC_CONSTANT | SDL_HAPTIC_SPRING | SDL_HAPTIC_DAMPER |
                                                    SDL_HAPTIC_SINE | SDL_HAPTIC_SQUARE | SDL_HAPTIC_AUTOCENTER))) ||
                        (!c.isWheel && c.rumble);
    out.rumbleOnly = c.rumble && !(c.haptic && c.features & (kWaves | SDL_HAPTIC_CONSTANT));
    out.deviceInstance = SDL_GetJoystickID(c.joystick());
    out.inputReady = c.inputArmed;
    resendRumble(c);
    sendRumble(c); // the effects' rumble as it changes
    readState(c, out, _controllerProfile[0]);
    settings::calibrateController(out, _controllerProfile[0]);
    settings::armReconnectedController(out, c.inputArmed);
    readAuxiliary(0, out);
    filterControllerSample(0, out);
    return true;
}

void SdlSystem::refreshControllerMapping(SDL_JoystickID id) {
    for (int player = 0; player < 2; ++player) {
        auto *controller = player == 0 ? _controller.get() : _second.get();
        if (!controller || !controller->connected() || SDL_GetJoystickID(controller->joystick()) != id)
            continue;
        controller->bindingAliases =
            primaryBindingAliases(controller->deviceKey, player, _controllerProfile[player], _pedalProfile[player]);
        stopForces(*controller);
        controller->inputArmed = false;
        invalidateNormalizedEvents(player);
        _analogueFilter[player].reset();
    }
}

void SdlSystem::closeSecond() {
    _analogueFilter[1].reset();
    if (!_second)
        return;
    closeDevices(*_second);
    retainForceReport(*_second);
    _second.reset();
}

void SdlSystem::setWheelPedals(int index, int accelerator, int brake) {
    if (index == 0) {
        setWheelPedals(accelerator, brake);
        return;
    }
    if (index != 1)
        return;
    _secondAccelerator =
        _controllerProfile[1].acceleratorAxis >= 0 ? _controllerProfile[1].acceleratorAxis : accelerator;
    _secondBrake = _controllerProfile[1].brakeAxis >= 0 ? _controllerProfile[1].brakeAxis : brake;
    if (_second && (_second->accelerator != _secondAccelerator || _second->brake != _secondBrake)) {
        _second->accelerator = _secondAccelerator;
        _second->brake = _secondBrake;
        _second->pedalAxis[0] = _second->pedalAxis[1] = -1;
        _second->inputArmed = false;
        stopForces(*_second);
        invalidateNormalizedEvents(1);
        _analogueFilter[1].reset();
    }
}

bool SdlSystem::readGamepad(int index, GamepadState &out) {
    if (index == 0)
        return readGamepad(out);
    out = GamepadState{};
    if (index != 1)
        return false;
    if (!controllerInputAllowed()) {
        suspendControllerInput();
        return false;
    }
    // Reserve the first device before selecting the second, without sampling
    // player one's inputs, advancing its arming latch or refreshing its forces.
    ensurePrimaryController();
    SDL_Joystick *firstJoystick = _controller ? _controller->joystick() : nullptr;
    const SDL_JoystickID firstId = firstJoystick ? SDL_GetJoystickID(firstJoystick) : 0;
    if (_second && (!_second->connected() || SDL_GetJoystickID(_second->joystick()) == firstId)) {
        invalidateNormalizedEvents(1);
        closeSecond();
    }
    if (!_second) {
        auto second = std::make_unique<Controller>();
        auto choices = devices();
        const auto &preferred = _lastAutomaticDevice[1];
        if (!preferred.empty())
            std::stable_partition(choices.begin(), choices.end(), [&](const auto &d) { return d.key == preferred; });
        for (const auto &d : choices) {
            if (_controllerDevice[1] == "disabled")
                break;
            bool assignedAuxiliary = false;
            for (const auto &roles : _auxiliaryDevice)
                for (const auto &key : roles)
                    assignedAuxiliary |= key == d.key;
            if (assignedAuxiliary)
                continue;
            if (d.id == firstId)
                continue;
            if (!_controllerDevice[1].empty() && _controllerDevice[1] != "auto" && d.key != _controllerDevice[1])
                continue;
            if (d.key == _controllerDevice[0])
                continue;
            if (d.pad)
                second->gamepad = SDL_OpenGamepad(d.id);
            else
                second->wheel = SDL_OpenJoystick(d.id);
            if (second->gamepad || second->wheel) {
                if (_controllerDevice[1].empty() || _controllerDevice[1] == "auto")
                    _lastAutomaticDevice[1] = d.key;
                second->deviceKey = d.key;
                second->bindingAliases = primaryBindingAliases(d.key, 1, _controllerProfile[1], _pedalProfile[1]);
                break;
            }
        }
        if (!second->gamepad && !second->wheel) {
            const bool connected = readAuxiliary(1, out);
            filterControllerSample(1, out);
            return connected;
        }
        second->isWheel = second->wheel || SDL_GetJoystickType(second->joystick()) == SDL_JOYSTICK_TYPE_WHEEL;
        second->accelerator = _secondAccelerator;
        second->brake = _secondBrake;
        openForces(*second);
        second->autoCentreGain = static_cast<int>(
            std::lround(100 * _controllerProfile[1].wheelAutoCentre * _controllerProfile[1].wheelForce));
        if (second->haptic && (second->features & SDL_HAPTIC_AUTOCENTER))
            SDL_SetHapticAutocenter(second->haptic, 0);
        _second = std::move(second);
    }
    if (_second->inputArmed)
        retryHapticOpen(*_second);
    out.bindingAliases = _second->bindingAliases;
    out.wheel = _second->isWheel;
    out.forceFeedback =
        (_second->haptic && (_second->features & (SDL_HAPTIC_CONSTANT | SDL_HAPTIC_SPRING | SDL_HAPTIC_DAMPER |
                                                  SDL_HAPTIC_SINE | SDL_HAPTIC_SQUARE | SDL_HAPTIC_AUTOCENTER))) ||
        (!_second->isWheel && _second->rumble);
    out.deviceInstance = SDL_GetJoystickID(_second->joystick());
    out.inputReady = _second->inputArmed;
    resendRumble(*_second);
    readState(*_second, out, _controllerProfile[1]);
    settings::calibrateController(out, _controllerProfile[1]);
    settings::armReconnectedController(out, _second->inputArmed);
    readAuxiliary(1, out);
    filterControllerSample(1, out);
    return true;
}

void SdlSystem::setGamepadForce(const GamepadForce &f) {
    if (!controllerInputAllowed()) {
        suspendControllerInput();
        return;
    }
    if (_controller && _controller->inputArmed)
        applyForce(*_controller, settings::calibrateForce(f, _controllerProfile[0], _controller->isWheel));
}

void SdlSystem::setGamepadForce(int index, const GamepadForce &f) {
    if (index == 0)
        setGamepadForce(f);
    else if (index == 1) {
        if (!controllerInputAllowed()) {
            suspendControllerInput();
            return;
        }
        if (_second && _second->inputArmed)
            applyForce(*_second, settings::calibrateForce(f, _controllerProfile[1], _second->isWheel));
    }
}

void SdlSystem::openForces(Controller &c) {
    c.rumble = c.gamepad &&
               SDL_GetBooleanProperty(SDL_GetGamepadProperties(c.gamepad), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
    c.hapticOpenPending = c.connected() && SDL_IsJoystickHaptic(c.joystick());
    retryHapticOpen(c);
}

void SdlSystem::retryHapticOpen(Controller &c) {
    if (!c.hapticOpenPending || c.haptic || !c.connected())
        return;
    const auto now = SDL_GetTicks();
    if (now < c.hapticReopenAfter || !c.hapticOpenRetry.ready(now, true))
        return;
    if (SDL_WasInit(SDL_INIT_HAPTIC) || SDL_InitSubSystem(SDL_INIT_HAPTIC))
        c.haptic = SDL_OpenHapticFromJoystick(c.joystick());
    if (!c.haptic) {
        c.hapticOpenRetry.result(now, false);
        forceWarning(c.forceWarnings, 64, c.deviceKey, "haptic open failed");
        return;
    }

    c.features = SDL_GetHapticFeatures(c.haptic);
    // Establish a neutral device before accepting any new force request.
    bool neutral = SDL_StopHapticEffects(c.haptic);
    if (!neutral)
        forceWarning(c.forceWarnings, 256, c.deviceKey, "stop all haptics failed");
    if (c.features & SDL_HAPTIC_AUTOCENTER) {
        const bool centred = SDL_SetHapticAutocenter(c.haptic, 0);
        if (!centred)
            forceWarning(c.forceWarnings, 512, c.deviceKey, "stop automatic centring failed");
        neutral &= centred;
    }
    if (!neutral) {
        SDL_CloseHaptic(c.haptic);
        c.haptic = nullptr;
        c.features = 0;
        c.hapticOpenRetry.result(now, false);
        return;
    }
    c.appliedAutoCentre = 0;
    c.autoCentre = false;
    if ((c.features & SDL_HAPTIC_GAIN) && !SDL_SetHapticGain(c.haptic, 100))
        forceWarning(c.forceWarnings, 128, c.deviceKey, "hardware gain update failed");
    c.hapticOpenPending = false;
    c.hapticReopenAfter = 0;
    c.hapticOpenRetry.reset();
    for (int channel : {0, 1, 2, 3, 5})
        c.forceRetry[channel].reset();
}

void SdlSystem::resendRumble(Controller &c) {
    // A failed stop must never refresh the previous active motor values.
    if (c.rumbleStopPending) {
        if (c.connected() && c.rumble) {
            c.rumbleStopPending = !SDL_RumbleGamepad(c.gamepad, 0, 0, 0);
            if (c.rumbleStopPending)
                forceWarning(c.forceWarnings, 1024, c.deviceKey, "stop rumble failed");
        }
        return;
    }
    // The rumble runs out unless sent again.
    if (c.connected() && c.inputArmed && c.rumble && (c.rumbleLow || c.rumbleHigh) &&
        SDL_GetTicks() - c.rumbleSentMs > 500) {
        const auto now = SDL_GetTicks();
        if (!c.forceRetry[4].ready(now, true))
            return;
        const bool ok = SDL_RumbleGamepad(c.gamepad, c.rumbleLow, c.rumbleHigh, 1000);
        c.forceRetry[4].result(now, ok);
        if (!ok)
            forceWarning(c.forceWarnings, 16, c.deviceKey, "rumble refresh failed");
        c.rumbleSentMs = now;
    }
}

void SdlSystem::stopForces(Controller &c) {
    if (c.haptic) {
        bool stopped = SDL_StopHapticEffects(c.haptic);
        if (!stopped)
            forceWarning(c.forceWarnings, 256, c.deviceKey, "stop all haptics failed");
        for (int *id : {&c.constant, &c.spring, &c.damper, &c.periodic}) {
            if (*id >= 0)
                SDL_DestroyHapticEffect(c.haptic, *id);
            *id = -1;
        }
        if ((c.features & SDL_HAPTIC_AUTOCENTER) && !SDL_SetHapticAutocenter(c.haptic, 0)) {
            forceWarning(c.forceWarnings, 512, c.deviceKey, "stop automatic centring failed");
            stopped = false;
        }
        if (!stopped) {
            SDL_CloseHaptic(c.haptic);
            c.haptic = nullptr;
            c.features = 0;
            forgetHapticEffects(c);
            c.hapticOpenPending = c.connected() && SDL_IsJoystickHaptic(c.joystick());
            c.hapticReopenAfter = SDL_GetTicks() + 1000;
        }
        c.autoCentre = false;
        c.appliedAutoCentre = -1;
    }
    c.rumbleStopPending = c.gamepad && c.rumble && !SDL_RumbleGamepad(c.gamepad, 0, 0, 0);
    if (c.rumbleStopPending)
        forceWarning(c.forceWarnings, 1024, c.deviceKey, "stop rumble failed");
    c.rumbleLow = c.rumbleHigh = 0;
    for (auto &retry : c.forceRetry)
        retry.reset();
}

void SdlSystem::suspendControllerInput() {
    if (_controller)
        _controller->inputArmed = false;
    if (_second)
        _second->inputArmed = false;
    for (auto &roles : _auxiliaryArmed)
        for (auto &armed : roles)
            armed = false;
    _rawJoystickArmed = false;
    _controllerEvents.clear();
    for (int i = 0; i < 2; ++i) {
        _eventPad[i] = {};
        _eventPadConnected[i] = false;
    }
    releaseControllerForces();
}

void SdlSystem::releaseControllerForces() {
    for (auto &filter : _analogueFilter)
        filter.reset();
    if (_controller)
        stopForces(*_controller);
    if (_second)
        stopForces(*_second);
}

void SdlSystem::closeDevices(Controller &c) {
    stopForces(c);
    if (c.haptic)
        SDL_CloseHaptic(c.haptic); // its effects with it
    if (c.gamepad) {
        SDL_RumbleGamepad(c.gamepad, 0, 0, 0);
        SDL_CloseGamepad(c.gamepad);
    }
    if (c.wheel)
        SDL_CloseJoystick(c.wheel);
}

void SdlSystem::applyForce(Controller &c, const GamepadForce &f) {
    if (!c.connected())
        return;
    if (c.rumbleStopPending) {
        resendRumble(c);
        if (c.rumbleStopPending)
            return;
    }
    const auto now = SDL_GetTicks();
    unsigned requestedHaptics = 0;
    unsigned exhaustedHaptics = 0;
    auto observe = [&](int channel, bool active) {
        if (!active)
            return;
        ++requestedHaptics;
        if (c.forceRetry[channel].consecutiveFailures() >= 3)
            ++exhaustedHaptics;
    };
    auto deliver = [&](int channel, int &id, const SDL_HapticEffect &effect, bool active) {
        auto &retry = c.forceRetry[channel];
        if (!retry.ready(now, active)) {
            observe(channel, active);
            return false;
        }
        const bool ok = apply(c.haptic, id, effect, active);
        retry.result(now, ok);
        observe(channel, active);
        return ok;
    };
    bool constantDelivered = false;
    bool periodicDelivered = false;
    if (c.haptic) {
        const int centre = f.autoCentre ? c.autoCentreGain : 0;
        if ((c.features & SDL_HAPTIC_AUTOCENTER) && centre != c.appliedAutoCentre &&
            c.forceRetry[5].ready(now, centre != 0)) {
            const bool ok = SDL_SetHapticAutocenter(c.haptic, centre);
            c.forceRetry[5].result(now, ok);
            if (ok)
                c.appliedAutoCentre = centre;
            else
                forceWarning(c.forceWarnings, 32, c.deviceKey, "automatic centring update failed");
        }
        if (c.features & SDL_HAPTIC_AUTOCENTER)
            observe(5, centre != 0);
        c.autoCentre = f.autoCentre;
        if (c.features & SDL_HAPTIC_CONSTANT) {
            SDL_HapticEffect e = effectOf(SDL_HAPTIC_CONSTANT);
            e.constant.level = level(f.constant);
            constantDelivered = deliver(0, c.constant, e, e.constant.level != 0);
            if (!constantDelivered)
                forceWarning(c.forceWarnings, 1, c.deviceKey, "constant effect failed");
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
            if (!deliver(isSpring ? 1 : 2, isSpring ? c.spring : c.damper, e, k != 0 && saturation != 0))
                forceWarning(c.forceWarnings, isSpring ? 2 : 4, c.deviceKey,
                             isSpring ? "spring effect failed" : "damper effect failed");
        }
        // A sine or square, made again when it changes from one to the other.
        uint32_t wave = f.vibrationSquare ? SDL_HAPTIC_SQUARE : SDL_HAPTIC_SINE;
        // Prefer a smooth sine as the substitute for an unavailable square.
        // Do not substitute a harsher square for a requested sine.
        if (!(c.features & wave) && f.vibrationSquare && (c.features & SDL_HAPTIC_SINE))
            wave = SDL_HAPTIC_SINE;
        const bool square = wave == SDL_HAPTIC_SQUARE;
        if (!(c.features & wave) || f.vibration == 0) {
            discard(c.haptic, c.periodic);
            c.forceRetry[3].reset();
        } else {
            if (c.periodic >= 0 && c.periodicSquare != square)
                discard(c.haptic, c.periodic);
            c.periodicSquare = square;
            SDL_HapticEffect e = effectOf(uint16_t(wave));
            e.periodic.magnitude = level(f.vibration);
            e.periodic.period = uint16_t(std::clamp<uint32_t>(f.vibrationPeriodMs, 1, 65535));
            periodicDelivered = deliver(3, c.periodic, e, e.periodic.magnitude != 0);
            if (!periodicDelivered)
                forceWarning(c.forceWarnings, 8, c.deviceKey, "periodic effect failed");
        }
    }
    // Reopen only when every currently requested, supported haptic channel
    // has repeatedly failed. An isolated effect failure must not disrupt a
    // working spring, damper or centring effect.
    if (c.haptic && requestedHaptics && requestedHaptics == exhaustedHaptics) {
        forceWarning(c.forceWarnings, 2048, c.deviceKey, "haptic handle recovery scheduled");
        stopForces(c);
        SDL_CloseHaptic(c.haptic);
        c.haptic = nullptr;
        c.features = 0;
        forgetHapticEffects(c);
        c.hapticOpenPending = true;
        c.hapticReopenAfter = now + 1600;
        c.hapticOpenRetry.reset();
        return; // Do not replay this command on a replacement handle.
    }
    if (c.rumble && !c.isWheel) {
        // Only translate force channels that were not delivered by haptics.
        // Never translate centring or resistance into vibration.
        const auto motors = settings::fallbackRumble(f, constantDelivered, periodicDelivered);
        c.forceLow = motors.first;
        c.forceHigh = motors.second;
        sendRumble(c);
    }
}

void SdlSystem::sendRumble(Controller &c) {
    if (!c.connected() || !c.rumble || c.isWheel || !c.inputArmed)
        return;
    // The forces' share, then the effects its haptics don't play, each on
    // the motor its waves' speed suits, as setGamepadForce's vibration.
    float lowShare = c.forceLow;
    float highShare = c.forceHigh;
    const uint64_t now = SDL_GetTicks();
    for (const Controller::Effect &e : c.effects)
        if (e.used && e.playing && e.haptic < 0) {
            const float strength = gamepadEffectStrength(e.effect, e.iterations, now - e.startMs);
            const bool quick = e.effect.wave != GamepadEffect::Wave::kConstant && e.effect.periodMs < 50;
            (quick ? highShare : lowShare) += strength;
        }
    const auto motor = [](float v) { return uint16_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 65535)); };
    const uint16_t low = motor(lowShare);
    const uint16_t high = motor(highShare);
    if (low == 0 && high == 0) {
        if (c.rumbleLow || c.rumbleHigh || c.rumbleStopPending) {
            c.rumbleStopPending = !SDL_RumbleGamepad(c.gamepad, 0, 0, 0);
            if (c.rumbleStopPending)
                forceWarning(c.forceWarnings, 1024, c.deviceKey, "stop rumble failed");
        }
        c.rumbleLow = c.rumbleHigh = 0;
        c.forceRetry[4].reset();
    } else if (!c.rumbleStopPending && (low != c.rumbleLow || high != c.rumbleHigh) &&
               c.forceRetry[4].ready(now, true)) {
        const bool ok = SDL_RumbleGamepad(c.gamepad, low, high, 1000);
        c.forceRetry[4].result(now, ok);
        if (!ok)
            forceWarning(c.forceWarnings, 16, c.deviceKey, "rumble command failed");
        else {
            c.rumbleLow = low;
            c.rumbleHigh = high;
        }
        c.rumbleSentMs = SDL_GetTicks();
    }
}

void SdlSystem::forgetHapticEffects(Controller &c) {
    // Their handle is gone: each is felt in the rumble from now on, if
    // there is one, and is stopped.
    for (Controller::Effect &e : c.effects)
        if (e.haptic >= 0) {
            e.haptic = -1;
            e.playing = false;
        }
}

int SdlSystem::addGamepadEffect(const GamepadEffect &effect) {
    if (!controllerInputAllowed() || !ensurePrimaryController())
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
        sendRumble(c);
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
        sendRumble(c);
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
