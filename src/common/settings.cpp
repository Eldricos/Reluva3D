// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/settings.h"

#include "common/crt.h"
#include "common/picture_adjust.h"

#include "audio/mixer.h"
#include "common/config.h"
#include "common/maths.h"

#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <cmath>

namespace reluva::settings {

namespace {

const std::string *find(const std::map<std::string, std::string> &s, const char *key) {
    const auto it = s.find(key);
    return it == s.end() || it->second.empty() ? nullptr : &it->second;
}

bool flag(const std::map<std::string, std::string> &s, const char *key, bool fallback) {
    const std::string *v = find(s, key);
    return v ? *v != "0" : fallback;
}

} // namespace

ControllerProfile controllerProfile(const std::map<std::string, std::string> &s) {
    auto number = [&](const char *key, float fallback, float low, float high) {
        if (const auto *v = find(s, key)) {
            char *end = nullptr;
            const float n = std::strtof(v->c_str(), &end);
            if (end && end != v->c_str() && !*end && std::isfinite(n))
                return std::clamp(n, low, high);
        }
        return fallback;
    };
    ControllerProfile p;
    p.deadZone = number("dead_zone", 0, 0, 0.45f);
    p.sensitivity = number("sensitivity", 1, 0.25f, 2);
    p.triggerDeadZone = number("trigger_dead_zone", 0, 0, 0.45f);
    p.analogueSmoothing = number("analogue_smoothing", 0, 0, .10f);
    p.vibration = number("vibration", 1, 0, 1);
    p.invertLeftY = flag(s, "invert_left_y", false);
    p.invertRightY = flag(s, "invert_right_y", false);
    p.wheelDeadZone = number("wheel_dead_zone", 0, 0, .45f);
    p.wheelSensitivity = number("wheel_sensitivity", 1, .25f, 2);
    p.pedalDeadZone = number("pedal_dead_zone", 0, 0, .45f);
    p.wheelForce = number("wheel_force", 1, 0, 1);
    p.invertSteering = flag(s, "invert_steering", false);
    p.steeringAxis = static_cast<int>(number("steering_axis", 0, 0, 31));
    p.acceleratorAxis = static_cast<int>(number("accelerator_axis", -1, -1, 31));
    p.brakeAxis = static_cast<int>(number("brake_axis", -1, -1, 31));
    p.clutchAxis = static_cast<int>(number("clutch_axis", -1, -1, 31));
    p.steeringLeft = number("steering_left", -1, -1, 1);
    p.steeringCentre = number("steering_centre", 0, -1, 1);
    p.steeringRight = number("steering_right", 1, -1, 1);
    if (p.steeringCentre - p.steeringLeft < .05f || p.steeringRight - p.steeringCentre < .05f) {
        p.steeringLeft = -1;
        p.steeringCentre = 0;
        p.steeringRight = 1;
    }
    p.steeringCurve = number("steering_curve", 1, .25f, 4);
    p.pedalCurve = number("pedal_curve", 1, .25f, 4);
    p.stickCurve = number("stick_curve", 1, .25f, 4);
    p.combinedPedals = flag(s, "combined_pedals", false);
    p.wheelRotationDegrees = static_cast<int>(number("wheel_rotation_degrees", 0, 0, 2160));
    if (p.wheelRotationDegrees < 90)
        p.wheelRotationDegrees = 0;
    p.wheelAutoCentre = number("wheel_auto_centre", 1, 0, 1);
    p.wheelConstantGain = number("wheel_constant_gain", 1, 0, 1);
    p.wheelSpringGain = number("wheel_spring_gain", 1, 0, 1);
    p.wheelDamperGain = number("wheel_damper_gain", 1, 0, 1);
    p.wheelVibrationGain = number("wheel_vibration_gain", 1, 0, 1);
    p.invertForceFeedback = flag(s, "invert_force_feedback", false);
    p.acceleratorRest = number("accelerator_rest", 1, -1, 1);
    p.acceleratorFull = number("accelerator_full", -1, -1, 1);
    p.brakeRest = number("brake_rest", 1, -1, 1);
    p.brakeFull = number("brake_full", -1, -1, 1);
    p.clutchRest = number("clutch_rest", 1, -1, 1);
    p.clutchFull = number("clutch_full", -1, -1, 1);
    p.acceleratorCalibrated =
        flag(s, "accelerator_calibrated", false) && std::abs(p.acceleratorRest - p.acceleratorFull) >= .05f;
    p.brakeCalibrated = flag(s, "brake_calibrated", false) && std::abs(p.brakeRest - p.brakeFull) >= .05f;
    p.clutchCalibrated = flag(s, "clutch_calibrated", false) && std::abs(p.clutchRest - p.clutchFull) >= .05f;
    if (p.clutchAxis == p.steeringAxis || p.clutchAxis == p.acceleratorAxis || p.clutchAxis == p.brakeAxis)
        p.clutchAxis = -1;
    if (p.acceleratorAxis == p.steeringAxis || (!p.combinedPedals && p.acceleratorAxis == p.brakeAxis))
        p.acceleratorAxis = -1;
    if (p.brakeAxis == p.steeringAxis)
        p.brakeAxis = -1;
    if (p.combinedPedals && (p.acceleratorAxis < 0 || p.acceleratorAxis != p.brakeAxis ||
                             (p.acceleratorCalibrated && p.brakeCalibrated &&
                              (std::abs(p.acceleratorRest - p.brakeRest) > .05f ||
                               (p.acceleratorFull - p.acceleratorRest) * (p.brakeFull - p.brakeRest) >= 0)))) {
        // Invalid combined calibration must not apply both pedals together.
        if (p.acceleratorAxis == p.brakeAxis)
            p.acceleratorAxis = p.brakeAxis = -1;
        p.combinedPedals = false;
    }
    p.acceleratorCalibrated &= p.acceleratorAxis >= 0;
    p.brakeCalibrated &= p.brakeAxis >= 0;
    p.clutchCalibrated &= p.clutchAxis >= 0;
    return p;
}

PedalProfile pedalProfile(const std::map<std::string, std::string> &s) {
    PedalProfile p;
    auto number = [&](const std::string &key, float &out) {
        const auto *v = find(s, key.c_str());
        if (!v)
            return false;
        char *end = nullptr;
        out = std::strtof(v->c_str(), &end);
        return end != v->c_str() && !*end && std::isfinite(out);
    };
    const char *names[] = {"accelerator", "brake", "clutch"};
    for (int i = 0; i < 3; ++i) {
        const std::string name = names[i];
        float axis = -1;
        if (number(name + "_axis", axis) && axis >= 0 && axis < 32 && std::floor(axis) == axis &&
            number(name + "_rest", p.rest[i]) && number(name + "_full", p.full[i]) && std::abs(p.rest[i]) <= 1 &&
            std::abs(p.full[i]) <= 1 && std::abs(p.full[i] - p.rest[i]) >= .05f)
            p.axis[i] = static_cast<int>(axis);
    }
    if (p.axis[2] >= 0 && (p.axis[2] == p.axis[0] || p.axis[2] == p.axis[1]))
        p.axis[2] = -1;
    if (p.axis[0] >= 0 && p.axis[0] == p.axis[1] &&
        (std::abs(p.rest[0] - p.rest[1]) > .05f || (p.full[0] - p.rest[0]) * (p.full[1] - p.rest[1]) >= 0))
        p.axis[0] = p.axis[1] = -1;
    return p;
}

void calibrateAuxiliaryPedals(GamepadState &state, const PedalProfile &p, const ControllerProfile &response) {
    float *outputs[] = {&state.axes[5], &state.axes[4], &state.clutch};
    for (int i = 0; i < 3; ++i) {
        if (p.axis[i] < 0)
            continue;
        float value = 0;
        if (state.pedals.connected && p.axis[i] < state.pedals.axisCount && p.axis[i] < 32 &&
            std::abs(p.full[i] - p.rest[i]) >= .05f)
            value = std::clamp((state.pedals.axes[p.axis[i]] - p.rest[i]) / (p.full[i] - p.rest[i]), 0.0f, 1.0f);
        *outputs[i] =
            maths::pow(std::clamp((value - response.pedalDeadZone) / (1 - response.pedalDeadZone), 0.0f, 1.0f),
                       response.pedalCurve);
    }
}

bool auxiliaryNeutralForArming(const AuxiliaryInputState &state, const PedalProfile *profile) {
    if (!state.connected)
        return false;
    bool neutral = state.buttons == 0;
    if (profile)
        for (int i = 0; i < 3; ++i) {
            const int axis = profile->axis[i];
            if (axis < 0)
                continue;
            const float span = std::abs(profile->full[i] - profile->rest[i]);
            neutral &= axis < state.axisCount && axis < 32 && span >= .05f && std::isfinite(state.axes[axis]) &&
                       std::abs(state.axes[axis] - profile->rest[i]) <= .15f * span;
        }
    return neutral;
}

void armReconnectedAuxiliary(AuxiliaryInputState &state, const PedalProfile *profile, bool &armed) {
    if (!state.connected) {
        armed = false;
        state = {};
        return;
    }
    if (armed)
        return;
    armed = auxiliaryNeutralForArming(state, profile);
    // Suppress both raw and calibrated consumers for the entire arming sample.
    state = {};
    state.inputReady = false;
}

bool controllerNeutralForArming(const GamepadState &state) {
    bool neutral = state.buttons == 0 && state.physicalButtons == 0 && std::abs(state.clutch) <= .15f;
    for (float value : state.axes)
        neutral &= std::isfinite(value) && std::abs(value) <= .15f;
    return neutral;
}

void armReconnectedController(GamepadState &state, bool &armed) {
    if (armed)
        return;
    armed = controllerNeutralForArming(state);
    // The arming sample itself is neutral, so no held input leaks through.
    for (float &value : state.axes)
        value = 0;
    for (float &value : state.physicalAxes)
        value = 0;
    state.buttons = state.physicalButtons = state.virtualButtons = 0;
    state.clutch = 0;
}

bool controllerSourceChanged(const GamepadState &previous, const GamepadState &current) {
    return previous.deviceInstance != current.deviceInstance ||
           previous.pedals.deviceInstance != current.pedals.deviceInstance ||
           previous.shifter.deviceInstance != current.shifter.deviceInstance;
}

void AnalogueFilter::reset() {
    _valid = false;
}

void AnalogueFilter::update(GamepadState &state, float band, uint64_t now, bool active) {
    if (!active || !std::isfinite(band) || band <= 0) {
        reset();
        return;
    }
    const bool primaryReady = state.deviceInstance != 0 && state.inputReady;
    const bool pedalsReady = state.pedals.connected && state.pedals.inputReady;
    const uint64_t primary = primaryReady ? state.deviceInstance : 0;
    const uint64_t pedals = pedalsReady ? state.pedals.deviceInstance : 0;
    if (!primaryReady && !pedalsReady) {
        reset();
        return;
    }
    const bool fresh = !_valid || _primary != primary || _pedals != pedals || _primaryReady != primaryReady ||
                       _pedalsReady != pedalsReady || now < _time || now - _time > 100;
    const float weight = fresh ? 1.0f : 1.0f - maths::exp(-static_cast<float>(now - _time) / 12.0f);
    for (int i = 0; i < 6; ++i) {
        float &value = state.axes[i];
        if (!std::isfinite(value))
            value = 0;
        // Never delay a release, an endpoint, a reversal, or deliberate movement.
        if (fresh || value == 0 || std::abs(value) >= 1 || value * _values[i] < 0 ||
            std::abs(value) < std::abs(_values[i]) || std::abs(value - _values[i]) > band)
            _values[i] = value;
        else
            _values[i] += weight * (value - _values[i]);
        value = _values[i];
    }
    _time = now;
    _primary = primary;
    _pedals = pedals;
    _primaryReady = primaryReady;
    _pedalsReady = pedalsReady;
    _valid = true;
}

void calibrateController(GamepadState &state, const ControllerProfile &p) {
    if (state.wheel) {
        const float raw = std::clamp(state.axes[0], -1.0f, 1.0f);
        const float axis =
            std::clamp((raw - p.steeringCentre) / (raw < p.steeringCentre ? p.steeringCentre - p.steeringLeft
                                                                          : p.steeringRight - p.steeringCentre),
                       -1.0f, 1.0f);
        state.axes[0] = std::copysign(
            std::clamp((std::abs(axis) - p.wheelDeadZone) / (1 - p.wheelDeadZone) * p.wheelSensitivity, 0.0f, 1.0f),
            axis);
        state.axes[0] = std::copysign(maths::pow(std::abs(state.axes[0]), p.steeringCurve), state.axes[0]);
        if (p.invertSteering)
            state.axes[0] = -state.axes[0];
        for (int i = 4; i < 6; ++i)
            state.axes[i] = maths::pow(
                std::clamp((state.axes[i] - p.pedalDeadZone) / (1 - p.pedalDeadZone), 0.0f, 1.0f), p.pedalCurve);
        state.clutch =
            maths::pow(std::clamp((state.clutch - p.pedalDeadZone) / (1 - p.pedalDeadZone), 0.0f, 1.0f), p.pedalCurve);
        return;
    }
    for (int i = 0; i < 4; ++i) {
        const float axis = std::clamp(state.axes[i], -1.0f, 1.0f);
        const float magnitude =
            std::clamp((std::abs(axis) - p.deadZone) / (1 - p.deadZone) * p.sensitivity, 0.0f, 1.0f);
        state.axes[i] = std::copysign(maths::pow(magnitude, p.stickCurve), axis);
    }
    if (p.invertLeftY)
        state.axes[1] = -state.axes[1];
    if (p.invertRightY)
        state.axes[3] = -state.axes[3];
    for (int i = 4; i < 6; ++i)
        state.axes[i] = std::clamp((state.axes[i] - p.triggerDeadZone) / (1 - p.triggerDeadZone), 0.0f, 1.0f);
}

bool ForceRetry::ready(uint64_t now, bool active) const {
    return !active || now >= _retryAt;
}

void ForceRetry::result(uint64_t now, bool success) {
    if (success) {
        reset();
        return;
    }
    _failures = std::min(_failures + 1, 5u);
    _retryAt = now + (100u << (_failures - 1));
}

void ForceRetry::reset() {
    _retryAt = 0;
    _failures = 0;
}

GamepadForce calibrateForce(GamepadForce force, const ControllerProfile &p, bool wheel) {
    auto bounded = [](float v, float low, float high) { return std::isfinite(v) ? std::clamp(v, low, high) : 0.0f; };
    force.constant = bounded(force.constant, -1, 1);
    force.spring = bounded(force.spring, 0, 1);
    force.damper = bounded(force.damper, 0, 1);
    force.vibration = bounded(force.vibration, 0, 1);
    force.springCentre = bounded(force.springCentre, -1, 1);
    force.springSaturation = bounded(force.springSaturation, 0, 1);
    const float gain = bounded(wheel ? p.wheelForce : p.vibration, 0, 1);
    if (!wheel) {
        force.constant *= gain;
        force.vibration *= gain;
        force.spring = force.damper = 0;
        force.autoCentre = false;
    } else {
        force.constant *= gain * bounded(p.wheelConstantGain, 0, 1);
        const float springGain = gain * bounded(p.wheelSpringGain, 0, 1);
        force.spring *= springGain;
        force.springSaturation *= springGain;
        force.damper *= gain * bounded(p.wheelDamperGain, 0, 1);
        force.vibration *= gain * bounded(p.wheelVibrationGain, 0, 1);
        // Steering inversion transforms the coordinate system; independent
        // force reversal changes push direction, not the spring target.
        if (p.invertSteering) {
            force.constant = -force.constant;
            force.springCentre = -force.springCentre;
        }
        if (p.invertForceFeedback)
            force.constant = -force.constant;
        if (gain == 0)
            force.autoCentre = false;
    }
    return force;
}

std::pair<float, float> fallbackRumble(const GamepadForce &force, bool constantDelivered, bool periodicDelivered) {
    const bool quick = force.vibrationPeriodMs > 0 && force.vibrationPeriodMs < 50;
    const float constant =
        constantDelivered || !std::isfinite(force.constant) ? 0 : std::clamp(std::abs(force.constant), 0.0f, 1.0f);
    const float vibration =
        periodicDelivered || !std::isfinite(force.vibration) ? 0 : std::clamp(force.vibration, 0.0f, 1.0f);
    return {std::min(1.0f, constant + (quick ? 0 : vibration)), quick ? vibration : 0};
}

GearSelection decodeGearSelection(uint32_t selected, int forwardGears) {
    if (!selected)
        return {0, true};
    if (selected & (selected - 1))
        return {};
    if (selected == 1)
        return {-1, true};
    for (int gear = 1; gear <= std::clamp(forwardGears, 0, 8); ++gear)
        if (selected == (1u << gear))
            return {gear, true};
    return {};
}

int captureGearButton(bool connected, uint32_t buttons, bool &armed) {
    if (!connected || (buttons && (buttons & (buttons - 1)))) {
        armed = false;
        return -1;
    }
    if (!buttons) {
        armed = true;
        return -1;
    }
    if (!armed)
        return -1;
    armed = false;
    for (int button = 0; button < 32; ++button)
        if (buttons == (1u << button))
            return button;
    return -1;
}

const char *rendererLabel(const std::string &value) {
    static const std::pair<const char *, const char *> kLabels[] = {
        {"direct3d", "Direct3D"}, {"glide", "Glide"}, {"opengl", "OpenGL"}, {"software", "Software"}};
    for (const auto &[shared, label] : kLabels)
        if (value == shared)
            return label;
    return nullptr;
}

std::string gearButtonKey(int player, int selector) {
    return "gear_button_" + std::to_string(selector) + (player == 1 ? "_p2" : "");
}

std::string shifterPositionKey(int player, int selector) {
    return "shifter_position_" + std::to_string(selector) + (player == 1 ? "_p2" : "");
}
std::string shifterAxisKey(int player, int axis) {
    return "shifter_axis_" + std::to_string(axis) + (player == 1 ? "_p2" : "");
}
std::string shifterAxisModeKey(int player) {
    return player == 1 ? "shifter_axis_mode_2" : "shifter_axis_mode";
}
std::string shifterToleranceKey(int player) {
    return player == 1 ? "shifter_tolerance_2" : "shifter_tolerance";
}

std::string shifterCalibrationKey(int player, int selector) {
    return shifterPositionKey(player, selector) + "_identity";
}

bool drivingSetting(const std::string &key) {
    for (const char *prefix : {"pedal_device", "shifter_", "transmission_mode", "clutch_", "gear_button_"})
        if (key.starts_with(prefix))
            return true;
    return false;
}

bool secondPlayerSetting(const std::string &key) {
    if (key == kSecondControllerProfile || key == kSecondControllerDevice)
        return true;
    return drivingSetting(key) && (key.ends_with("_2") || key.find("_p2") != std::string::npos);
}

std::string shifterCalibrationIdentity(const std::map<std::string, std::string> &s, int player) {
    if (player < 0 || player > 1)
        return {};
    const auto *device = find(s, kShifterDevice[player]);
    const auto *x = find(s, shifterAxisKey(player, 0).c_str());
    const auto *y = find(s, shifterAxisKey(player, 1).c_str());
    if (!device || device->empty() || *device == "disabled" || *device == "auto" || !x)
        return {};
    return *device + "|" + *x + "|" + (y ? *y : "-1");
}

void StablePosition::reset() {
    _count = _next = 0;
}

void StablePosition::sample(float x, float y) {
    if (!std::isfinite(x) || !std::isfinite(y) || std::abs(x) > 1 || std::abs(y) > 1) {
        reset();
        return;
    }
    _samples[_next] = {x, y};
    _next = (_next + 1) % _samples.size();
    if (_count < _samples.size())
        ++_count;
}

bool StablePosition::average(float tolerance, float &x, float &y) const {
    if (_count != _samples.size() || !std::isfinite(tolerance) || tolerance <= 0)
        return false;
    float mean[2] = {};
    for (int axis = 0; axis < 2; ++axis) {
        float low = _samples[0][axis];
        float high = low;
        for (const auto &sample : _samples) {
            low = std::min(low, sample[axis]);
            high = std::max(high, sample[axis]);
            mean[axis] += sample[axis];
        }
        if (high - low > tolerance)
            return false;
        mean[axis] /= static_cast<float>(_samples.size());
    }
    x = mean[0];
    y = mean[1];
    return true;
}

void StableAxes::reset() {
    _axes.clear();
}

void StableAxes::sample(const std::vector<float> &axes) {
    if (axes.empty() ||
        std::any_of(axes.begin(), axes.end(), [](float v) { return !std::isfinite(v) || std::abs(v) > 1; })) {
        reset();
        return;
    }
    if (_axes.size() != axes.size()) {
        reset();
        _axes.resize(axes.size());
    }
    for (size_t i = 0; i < axes.size(); ++i)
        _axes[i].sample(axes[i], 0);
}

bool StableAxes::average(float tolerance, std::vector<float> &axes) const {
    if (_axes.empty())
        return false;
    std::vector<float> result(_axes.size());
    for (size_t i = 0; i < _axes.size(); ++i) {
        float unused = 0;
        if (!_axes[i].average(tolerance, result[i], unused))
            return false;
    }
    axes = std::move(result);
    return true;
}

TransmissionProfile transmissionProfile(const std::map<std::string, std::string> &s, int player) {
    TransmissionProfile p;
    if (player < 0 || player > 1)
        return p;
    if (const auto *mode = find(s, kTransmissionMode[player])) {
        if (*mode == "sequential")
            p.mode = TransmissionMode::kSequential;
        else if (*mode == "hpattern")
            p.mode = TransmissionMode::kHPattern;
    }
    p.clutchRequired = flag(s, kClutchRequired[player], false);
    if (const auto *value = find(s, kClutchThreshold[player])) {
        char *end = nullptr;
        const float n = std::strtof(value->c_str(), &end);
        if (end != value->c_str() && !*end && std::isfinite(n))
            p.clutchThreshold = std::clamp(n, .05f, 1.0f);
    }
    p.axisMode = flag(s, shifterAxisModeKey(player).c_str(), false);
    if (p.axisMode) {
        for (int a = 0; a < 2; ++a) {
            const auto key = shifterAxisKey(player, a);
            if (const auto *value = find(s, key.c_str())) {
                char *end = nullptr;
                const long n = std::strtol(value->c_str(), &end, 10);
                if (end != value->c_str() && !*end && n >= -1 && n < 32)
                    p.positionAxis[a] = static_cast<int>(n);
                else
                    p.valid = false;
            }
        }
        if (p.positionAxis[0] < 0 || p.positionAxis[0] == p.positionAxis[1])
            p.valid = false;
        const auto toleranceKey = shifterToleranceKey(player);
        if (const auto *value = find(s, toleranceKey.c_str())) {
            char *end = nullptr;
            const float n = std::strtof(value->c_str(), &end);
            if (end != value->c_str() && !*end && std::isfinite(n) && n >= .02f && n <= .4f)
                p.tolerance = n;
            else
                p.valid = false;
        }
        const auto identity = shifterCalibrationIdentity(s, player);
        for (int i = 0; i < 10; ++i) {
            const auto key = shifterPositionKey(player, i);
            if (const auto *value = find(s, key.c_str())) {
                const auto *savedIdentity = find(s, shifterCalibrationKey(player, i).c_str());
                if (identity.empty() || !savedIdentity || *savedIdentity != identity) {
                    p.valid = false;
                    continue;
                }
                char *end = nullptr;
                const float x = std::strtof(value->c_str(), &end);
                if (end == value->c_str() || *end != ',' || !std::isfinite(x) || std::abs(x) > 1) {
                    p.valid = false;
                    continue;
                }
                const char *second = end + 1;
                const float y = std::strtof(second, &end);
                if (end == second || *end || !std::isfinite(y) || std::abs(y) > 1) {
                    p.valid = false;
                    continue;
                }
                p.position[i][0] = x;
                p.position[i][1] = y;
                p.positionSet[i] = true;
            }
        }
        bool anyGear = false;
        for (int i = 0; i < 9; ++i)
            anyGear |= p.positionSet[i];
        if (!p.positionSet[9] || !anyGear)
            p.valid = false;
        for (int i = 0; i < 10; ++i)
            for (int j = i + 1; j < 10; ++j)
                if (p.positionSet[i] && p.positionSet[j] &&
                    std::abs(p.position[i][0] - p.position[j][0]) <= 2 * p.tolerance &&
                    (p.positionAxis[1] < 0 || std::abs(p.position[i][1] - p.position[j][1]) <= 2 * p.tolerance))
                    p.valid = false;
        return p;
    }
    uint32_t used = 0;
    for (int i = 0; i < 9; ++i) {
        const auto key = gearButtonKey(player, i);
        if (const auto *value = find(s, key.c_str())) {
            char *end = nullptr;
            const long n = std::strtol(value->c_str(), &end, 10);
            if (end != value->c_str() && !*end && n >= 0 && n < 32) {
                p.gearButton[i] = static_cast<int>(n);
                const uint32_t bit = 1u << n;
                if (used & bit)
                    p.valid = false;
                used |= bit;
            }
        }
    }
    return p;
}

GearSelection selectedGear(const TransmissionProfile &profile, const AuxiliaryInputState &shifter, int forwardGears) {
    if (!profile.valid || profile.mode != TransmissionMode::kHPattern || !shifter.connected || !shifter.inputReady)
        return {};
    if (profile.axisMode) {
        const int x = profile.positionAxis[0];
        const int y = profile.positionAxis[1];
        if (x < 0 || x >= 32 || x >= shifter.axisCount || y >= 32 || y >= shifter.axisCount ||
            !std::isfinite(shifter.axes[x]) || (y >= 0 && !std::isfinite(shifter.axes[y])))
            return {};
        int match = -1;
        for (int i = 0; i < 10; ++i) {
            if (!profile.positionSet[i] || std::abs(shifter.axes[x] - profile.position[i][0]) > profile.tolerance ||
                (y >= 0 && std::abs(shifter.axes[y] - profile.position[i][1]) > profile.tolerance))
                continue;
            if (match >= 0)
                return {};
            match = i;
        }
        if (match == 9)
            return {0, true};
        if (match < 0)
            return {};
        return decodeGearSelection(1u << match, forwardGears);
    }
    uint32_t selected = 0;
    uint32_t used = 0;
    for (int i = 0; i < 9; ++i) {
        const int button = profile.gearButton[i];
        if (button < 0 || button >= 32)
            continue;
        const uint32_t bit = 1u << button;
        if (used & bit)
            return {};
        used |= bit;
        if (shifter.buttons & bit)
            selected |= 1u << i;
    }
    if (!used)
        return {};
    return decodeGearSelection(selected, forwardGears);
}

uint32_t transmissionButtons(const TransmissionProfile &profile, GearSelection selection, float clutch) {
    if (profile.mode != TransmissionMode::kHPattern)
        return 0;
    const bool depressed = std::isfinite(clutch) && clutch >= profile.clutchThreshold;
    uint32_t buttons = depressed ? 1u << 11 : 0;
    if (profile.valid && selection.valid && selection.gear >= -1 && selection.gear <= 8 && selection.gear != 0)
        buttons |= 1u << (selection.gear < 0 ? 0 : selection.gear);
    return buttons;
}

bool transmissionReservesButton(const TransmissionProfile &profile, const std::string &action) {
    if (profile.mode != TransmissionMode::kHPattern)
        return false;
    return (action.size() == 7 && action.compare(0, 6, "button") == 0 && action[6] >= '0' && action[6] <= '8') ||
           action == "button11";
}

void GearSelector::reset() {
    _instance = 0;
    _armed = false;
    _last = {};
}

GearSelection GearSelector::update(const TransmissionProfile &profile, const AuxiliaryInputState &shifter,
                                   int forwardGears) {
    if (!profile.valid || profile.mode != TransmissionMode::kHPattern || !shifter.connected || !shifter.inputReady) {
        reset();
        return {};
    }
    if (_instance != shifter.deviceInstance) {
        reset();
        _instance = shifter.deviceInstance;
    }
    auto next = selectedGear(profile, shifter, forwardGears);
    if (!_armed) {
        if (next.valid && next.gear == 0)
            _armed = true;
        else
            return {};
    }
    // Retain the previous engaged gear only just outside its entry region.
    // Never override a valid new selection or preserve neutral outside its region.
    if (!next.valid && profile.axisMode && _last.valid && _last.gear != 0) {
        const int selector = _last.gear < 0 ? 0 : _last.gear;
        const int x = profile.positionAxis[0];
        const int y = profile.positionAxis[1];
        const float exitTolerance = profile.tolerance * 1.25f;
        if (selector >= 0 && selector < 9 && _last.gear <= forwardGears && profile.positionSet[selector] && x >= 0 &&
            x < 32 && x < shifter.axisCount && y < 32 && y < shifter.axisCount && std::isfinite(shifter.axes[x]) &&
            std::abs(shifter.axes[x] - profile.position[selector][0]) <= exitTolerance &&
            (y < 0 || (std::isfinite(shifter.axes[y]) &&
                       std::abs(shifter.axes[y] - profile.position[selector][1]) <= exitTolerance)))
            next = _last;
    }
    _last = next;
    return next;
}

const std::vector<const char *> &lookKeys() {
    static const std::vector<const char *> kKeys{kPixels,     kShaderScaling, kBrightness, kContrast,    kScanlines,
                                                 kMask,       kVignette,      kCrtPreset,  kMaskType,    kConvergence,
                                                 kDoubleScan, kCurvature,     kCorners,    kBloom,       kHalation,
                                                 kComposite,  kPersistence,   kInterlace,  kRendererLook};
    return kKeys;
}

std::map<std::string, std::string> withDisplayProfile(std::map<std::string, std::string> s,
                                                      const std::map<std::string, std::string> &profile) {
    for (const char *key : lookKeys()) {
        s.erase(key);
        if (const auto it = profile.find(key); it != profile.end())
            s[key] = it->second;
    }
    return s;
}

GraphicsOptions graphics(const std::map<std::string, std::string> &s) {
    GraphicsOptions g;
    // A count of samples or of anisotropy: the most of the steps at or below it.
    const auto steps = [](const std::string &v, std::initializer_list<int> counts) {
        if (v == "off")
            return 1;
        const int n = std::atoi(v.c_str());
        int best = 0;
        for (int c : counts)
            if (c <= n)
                best = c;
        return best;
    };
    if (const std::string *v = find(s, kAntialiasing))
        g.samples = steps(*v, {2, 4, 8});
    if (const std::string *v = find(s, kTextureFiltering))
        g.trilinear = *v == "trilinear";
    if (const std::string *v = find(s, kAnisotropy))
        g.anisotropy = steps(*v, {2, 4, 8, 16});
    if (const std::string *v = find(s, kLodBias))
        g.lodBias = std::clamp(static_cast<float>(std::atof(v->c_str())), -2.0f, 2.0f);
    if (const std::string *v = find(s, kRenderScale))
        g.renderScale = *v == "window" ? GraphicsOptions::kAsTheWindow
                        : v->empty()   ? 0
                                       : std::clamp(std::atoi(v->c_str()), 1, 4);
    if (const std::string *v = find(s, kEdgeSmoothing))
        g.edgeSmoothing = *v == "morphological";
    if (const std::string *v = find(s, kSharp2D))
        g.sharp2D = *v == "on";
    if (const std::string *v = find(s, kDither))
        g.dither = *v == "game";
    if (const std::string *v = find(s, kSupersampling))
        g.supersampling = std::clamp(std::atoi(v->c_str()), 1, 4); // "off" and "" read as 0
    return g;
}

void fitFrameCap(DisplayOptions &d, int lowest, int highest) {
    if (d.fpsAsDisplay) {
        // The range supportedFps accepts, but for a rate not known yet.
        const bool ranged = lowest >= 15 && highest >= lowest && highest <= 360;
        d.fpsAsDisplay = ranged;
        d.fpsLowest = ranged ? lowest : 0;
        d.fpsLimit = ranged ? highest : 0;
        d.fpsRate = FrameRate::whole(d.fpsLimit);
        return;
    }
    const int whole = supportedFps(d.fpsLimit, lowest, highest);
    if (whole != d.fpsLimit)
        d.fpsRate = FrameRate::whole(whole);
    d.fpsLimit = whole;
    // A cap below the lowest whole rate, as 29.97 under 30, would slow the game.
    if (d.fpsRate && !rateWithin(d.fpsRate, lowest, highest)) {
        d.fpsRate = {};
        d.fpsLimit = 0;
    }
}

DisplayOptions display(const std::map<std::string, std::string> &s) {
    DisplayOptions d;
    if (const std::string *v = find(s, kCrtPreset))
        crt::applyPreset(d, *v);
    d.fullscreen = flag(s, kFullscreen, d.fullscreen);
    if (const auto *v = find(s, kFullscreenMode))
        d.fullscreenMode = *v == "exclusive" ? "exclusive" : "borderless";
    if (const auto *v = find(s, kFpsLimit)) {
        const FrameRate rate = FrameRate::parse(*v);
        if (*v == "display")
            d.fpsAsDisplay = true;
        else if (rate && rateWithin(rate, 15, 360) == rate) {
            d.fpsRate = rate;
            d.fpsLimit = rate.rounded();
        }
    }
    d.confineMouse = flag(s, kConfineMouse, false);
    d.manualPause = flag(s, kManualPause, false);
    if (const std::string *v = find(s, kGameSpeed))
        d.gameSpeed = std::clamp(std::atoi(v->c_str()), 25, 400);
    if (const auto *v = find(s, kAudioDevice))
        d.audioDevice = *v;
    if (const std::string *v = find(s, kWindowScale))
        d.windowScale = *v == "auto" ? DisplayOptions::kAutoScale : std::clamp(std::atoi(v->c_str()), 0, 8);
    if (const std::string *v = find(s, kFit))
        d.fit = *v == "stretch" ? DisplayOptions::Fit::kStretch
                : *v == "fill"  ? DisplayOptions::Fit::kFill
                                : DisplayOptions::Fit::kLetterbox;
    if (const std::string *v = find(s, kIntegerScaling))
        d.integerScaling = *v == "vertical"                  ? DisplayOptions::Whole::kVertical
                           : flag(s, kIntegerScaling, false) ? DisplayOptions::Whole::kBoth
                                                             : DisplayOptions::Whole::kOff;
    if (const std::string *v = find(s, kAspect))
        d.aspect = *v == "auto"  ? DisplayOptions::Aspect::kAuto
                   : *v == "4:3" ? DisplayOptions::Aspect::k4x3
                                 : DisplayOptions::Aspect::kSquare;
    if (const std::string *v = find(s, kOverscan))
        d.overscan = std::clamp(std::atoi(v->c_str()), 0, 10);
    if (const std::string *v = find(s, kZoom))
        d.zoom = std::clamp(std::atoi(v->c_str()), 100, 400);
    if (const std::string *v = find(s, kShaderScaling))
        d.shaderScaling = *v == "1";
    d.paletteOnGpu = flag(s, kPaletteOnGpu, false);
    d.blackFrames = flag(s, kBlackFrames, false);
    if (const std::string *v = find(s, kScanlines))
        d.scanlines = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kBrightness))
        d.brightness = std::clamp(std::atoi(v->c_str()), 50, 200);
    if (const std::string *v = find(s, kContrast))
        d.contrast = std::clamp(std::atoi(v->c_str()), 50, 200);
    if (const std::string *v = find(s, kColourVision))
        d.colourVision = colourVisionFromSetting(*v);
    if (const std::string *v = find(s, kPixels))
        d.pixels = *v == "nearest"     ? DisplayOptions::Pixels::kNearest
                   : *v == "smooth"    ? DisplayOptions::Pixels::kSmooth
                   : *v == "prescaled" ? DisplayOptions::Pixels::kPrescaled
                                       : DisplayOptions::Pixels::kSharp;
    if (const std::string *v = find(s, kMask))
        d.mask = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kVignette))
        d.vignette = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kMaskType))
        d.maskType = *v == "slot"     ? DisplayOptions::Mask::kSlot
                     : *v == "shadow" ? DisplayOptions::Mask::kShadow
                                      : DisplayOptions::Mask::kGrille;
    if (const std::string *v = find(s, kConvergence))
        d.convergence = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kDoubleScan))
        d.doubleScan = *v == "1"      ? DisplayOptions::DoubleScan::kOn
                       : *v == "auto" ? DisplayOptions::DoubleScan::kAuto
                                      : DisplayOptions::DoubleScan::kOff;
    if (const std::string *v = find(s, kCurvature))
        d.curvature = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kCorners))
        d.corners = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kBloom))
        d.bloom = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kHalation))
        d.halation = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kComposite))
        d.composite = std::clamp(std::atoi(v->c_str()), 0, 100);
    if (const std::string *v = find(s, kPersistence))
        d.persistence = std::clamp(std::atoi(v->c_str()), 0, 100);
    d.interlace = flag(s, kInterlace, false);
    if (const std::string *v = find(s, kRendererLook))
        d.voodooLook = *v == "voodoo";
    if (const std::string *v = find(s, kScreenshotSource))
        d.screenshotGame = *v == "game";
    if (const std::string *v = find(s, kRecordingFormat))
        d.recordUncompressed = *v == "uncompressed";
    if (const std::string *v = find(s, kRecordingFps)) {
        const int fps = std::atoi(v->c_str());
        if (fps == 25 || fps == 30 || fps == 50 || fps == 60)
            d.recordingFps = fps;
    }
    d.pauseOnFocusLoss = flag(s, kPauseOnFocusLoss, d.pauseOnFocusLoss);
    d.titleLanguage = flag(s, kTitleLanguage, d.titleLanguage);
    d.titleVersion = flag(s, kTitleVersion, d.titleVersion);
    d.titleFps = flag(s, kTitleFps, d.titleFps);
    d.vsync = flag(s, kVsync, d.vsync);
    if (const std::string *v = find(s, kVsync))
        d.adaptiveVsync = *v == "adaptive";
    return d;
}

bool moveOldKeys(Config &config) {
    bool moved = false;
    for (const std::string &section : config.sections()) {
        // Generations' starting volumes had the names every game's volumes
        // have now.
        if (config.get(section, "engine") == "stgenerations")
            for (const char *key : {kMusicVolume, kSpeechVolume, kEffectsVolume}) {
                if (!config.has(section, key))
                    continue;
                const std::string start = std::string("start_") + key;
                if (!config.has(section, start))
                    config.set(section, start, config.get(section, key));
                config.unset(section, key);
                moved = true;
            }
        // An instruments file chosen before there was a choice of synthesizer.
        if (!config.get(section, kMidiInstruments).empty() && !config.has(section, kMidiSynth)) {
            config.set(section, kMidiSynth, "file");
            moved = true;
        }
        if (!config.has(section, kOldSmooth))
            continue;
        if (!config.has(section, kPixels))
            config.set(section, kPixels, flag(config.values(section), kOldSmooth, false) ? "smooth" : "sharp");
        config.unset(section, kOldSmooth);
        moved = true;
    }
    return moved;
}

int volume(const std::map<std::string, std::string> &s, const char *key, int fallbackPercent) {
    int percent = fallbackPercent;
    if (const std::string *v = find(s, key)) {
        char *end = nullptr;
        const long n = std::strtol(v->c_str(), &end, 10);
        if (end && !*end)
            percent = int(n);
    }
    return std::clamp(percent, 0, 200) * audio::kMaxVolume / 100;
}

} // namespace reluva::settings
