// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/launcher_parts.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "common/settings.h"
#include "engines/registry.h"
#include "gui/library_layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <imgui.h>
#include <set>
#include <utility>

namespace reluva {

using namespace launcher_parts;

void Launcher::drawControllerProfiles() {
    if (!_controllerProfilesOpen) {
        _sys.stopForceTest();
        _profilePreview = {};
        return;
    }
    ImGui::SetNextWindowSize(
        ImVec2(layout::dialogExtent(520 * ImGui::GetStyle().FontScaleDpi, ImGui::GetMainViewport()->WorkSize.x),
               layout::dialogExtent(630 * ImGui::GetStyle().FontScaleDpi, ImGui::GetMainViewport()->WorkSize.y)),
        ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Controller profiles", &_controllerProfilesOpen)) {
        auto names = decodeCollections(_config.get(Config::kGlobalSection, "controller_profiles"));
        ImGui::InputText("New profile", _newProfileName, sizeof(_newProfileName));
        if (ImGui::Button("Create profile")) {
            const std::string name = _newProfileName;
            const bool valid =
                !name.empty() && name != "default" &&
                name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-") ==
                    std::string::npos;
            if (!valid || std::find(names.begin(), names.end(), name) != names.end())
                _status = "Choose a unique profile name using letters, numbers, spaces, hyphens or underscores.";
            else {
                names.push_back(name);
                _editingProfile = name;
                _config.set(Config::kGlobalSection, "controller_profiles", encodeCollections(names));
                _config.set(Config::engineSection("controller-profile:" + name), "dead_zone", "0");
                if (Error err = _config.save())
                    _status = err.message;
                _newProfileName[0] = 0;
            }
        }
        if (ImGui::BeginCombo("Edit profile", _editingProfile.empty() ? "Select a profile" : _editingProfile.c_str())) {
            for (const auto &name : names)
                if (ImGui::Selectable(name.c_str(), _editingProfile == name))
                    _editingProfile = name;
            ImGui::EndCombo();
        }
        if (std::find(names.begin(), names.end(), _editingProfile) != names.end()) {
            const auto section = Config::engineSection("controller-profile:" + _editingProfile);
            auto p = settings::controllerProfile(_config.values(section));
            bool changed = false;
            auto percent = [&](const char *label, const char *key, float &value, int low, int high) {
                int v = static_cast<int>(value * 100 + .5f);
                if (ImGui::SliderInt(label, &v, low, high, "%d%%")) {
                    value = v / 100.0f;
                    _config.set(section, key, std::to_string(value));
                    changed = true;
                }
            };
            auto toggle = [&](const char *label, const char *key, bool &value) {
                if (ImGui::Checkbox(label, &value)) {
                    _config.set(section, key, value ? "1" : "0");
                    changed = true;
                }
            };
            ImGui::SeparatorText("Gamepad");
            percent("Stick dead zone", "dead_zone", p.deadZone, 0, 45);
            percent("Sensitivity", "sensitivity", p.sensitivity, 25, 200);
            percent("Stick response curve", "stick_curve", p.stickCurve, 25, 400);
            percent("Trigger dead zone", "trigger_dead_zone", p.triggerDeadZone, 0, 45);
            percent("Analogue smoothing band", "analogue_smoothing", p.analogueSmoothing, 0, 10);
            ImGui::TextWrapped(
                "Optional small-change smoothing for normalized axes. Zero disables it; raw bindings and clutch are unchanged.");
            percent("Vibration", "vibration", p.vibration, 0, 100);
            toggle("Invert left Y", "invert_left_y", p.invertLeftY);
            toggle("Invert right Y", "invert_right_y", p.invertRightY);
            ImGui::SeparatorText("Racing wheel");
            percent("Steering dead zone", "wheel_dead_zone", p.wheelDeadZone, 0, 45);
            percent("Steering sensitivity", "wheel_sensitivity", p.wheelSensitivity, 25, 200);
            percent("Pedal dead zone", "pedal_dead_zone", p.pedalDeadZone, 0, 45);
            percent("Force feedback", "wheel_force", p.wheelForce, 0, 100);
            if (ImGui::TreeNode("Individual force effects")) {
                percent("Constant force", "wheel_constant_gain", p.wheelConstantGain, 0, 100);
                percent("Spring", "wheel_spring_gain", p.wheelSpringGain, 0, 100);
                percent("Damper", "wheel_damper_gain", p.wheelDamperGain, 0, 100);
                percent("Periodic vibration", "wheel_vibration_gain", p.wheelVibrationGain, 0, 100);
                toggle("Reverse constant force direction", "invert_force_feedback", p.invertForceFeedback);
                ImGui::TextDisabled("Individual gains multiply the overall wheel strength.");
                ImGui::TreePop();
            }
            percent("Automatic centring strength", "wheel_auto_centre", p.wheelAutoCentre, 0, 100);
            ImGui::TextWrapped(
                "Physical rotation range is configured in the wheel driver. The calibration wizard maps its measured endpoints to full steering.");
            percent("Steering response curve", "steering_curve", p.steeringCurve, 25, 400);
            percent("Pedal response curve", "pedal_curve", p.pedalCurve, 25, 400);
            toggle("Combined pedals", "combined_pedals", p.combinedPedals);
            toggle("Invert steering", "invert_steering", p.invertSteering);
            auto axis = [&](const char *label, const char *key, int value, std::initializer_list<int> excluded,
                            bool automatic, const char *calibrated) {
                const std::string current = value < 0 ? "Automatic" : std::to_string(value);
                if (ImGui::BeginCombo(label, current.c_str())) {
                    for (int i = automatic ? -1 : 0; i <= 31; ++i) {
                        if (i >= 0 && std::find(excluded.begin(), excluded.end(), i) != excluded.end())
                            continue;
                        const std::string text = i < 0 ? "Automatic" : std::to_string(i);
                        if (ImGui::Selectable(text.c_str(), value == i)) {
                            _config.set(section, key, std::to_string(i));
                            if (i != value) {
                                if (calibrated)
                                    _config.set(section, calibrated, "0");
                                else {
                                    _config.set(section, "steering_left", "-1");
                                    _config.set(section, "steering_centre", "0");
                                    _config.set(section, "steering_right", "1");
                                }
                            }
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
            };
            axis("Steering axis", "steering_axis", p.steeringAxis, {p.acceleratorAxis, p.brakeAxis, p.clutchAxis},
                 false, nullptr);
            axis("Accelerator axis", "accelerator_axis", p.acceleratorAxis,
                 {p.steeringAxis, p.clutchAxis, p.combinedPedals ? -1 : p.brakeAxis}, true, "accelerator_calibrated");
            axis("Brake axis", "brake_axis", p.brakeAxis,
                 {p.steeringAxis, p.clutchAxis, p.combinedPedals ? -1 : p.acceleratorAxis}, true, "brake_calibrated");
            axis("Clutch axis", "clutch_axis", p.clutchAxis, {p.steeringAxis, p.acceleratorAxis, p.brakeAxis}, true,
                 "clutch_calibrated");
            ImGui::SeparatorText("Live hardware input");
            const auto devices = SdlSystem::controllerDevices(true);
            std::string monitorLabel = "Select device";
            for (const auto &[id, label] : devices)
                if (id == _monitorDevice)
                    monitorLabel = label;
            if (ImGui::BeginCombo("Monitor device", monitorLabel.c_str())) {
                for (const auto &[id, label] : devices)
                    if (ImGui::Selectable((label + "##" + id).c_str(), id == _monitorDevice))
                        _monitorDevice = id;
                ImGui::EndCombo();
            }
            std::vector<float> raw;
            uint32_t buttons = 0;
            const bool connected =
                !_monitorDevice.empty() && SdlSystem::inspectController(_monitorDevice, raw, buttons);
            if (connected) {
                for (size_t i = 0; i < raw.size(); ++i) {
                    char label[64];
                    std::snprintf(label, sizeof(label), "Axis %zu: %.3f", i, double(raw[i]));
                    ImGui::ProgressBar((raw[i] + 1) / 2, ImVec2(-1, 0), label);
                }
                ImGui::Text("Pressed buttons: 0x%08x", unsigned(buttons));
            }
            const auto primaryDevices = SdlSystem::controllerDevices();
            const bool primary = std::any_of(primaryDevices.begin(), primaryDevices.end(),
                                             [&](const auto &device) { return device.first == _monitorDevice; });
            if (!connected || !primary)
                _profilePreview = {};
            if (!connected && !_monitorDevice.empty())
                ImGui::TextDisabled("Selected device disconnected; waiting for reconnection.");
            if (connected) {
                ImGui::SeparatorText("Calibrated gameplay preview");
                const auto current = settings::controllerProfile(_config.values(section));
                GamepadState preview;
                bool available = false;
                bool calibrated[3] = {};
                if (primary) {
                    available = SdlSystem::previewController(_monitorDevice, current, preview, _profilePreview);
                    if (available && preview.wheel)
                        ImGui::TextDisabled(
                            "Release pedals initially for automatic discovery; explicit calibration is more reliable.");
                } else {
                    const auto pedals =
                        settings::pedalProfile(_config.values(Config::engineSection("pedal-device:" + _monitorDevice)));
                    preview.pedals.connected = true;
                    preview.pedals.axisCount = static_cast<int>(std::min(raw.size(), size_t(32)));
                    for (int i = 0; i < preview.pedals.axisCount; ++i)
                        preview.pedals.axes[i] = raw[i];
                    preview.pedals.buttons = buttons;
                    for (int i = 0; i < 3; ++i)
                        calibrated[i] = pedals.axis[i] >= 0 && pedals.axis[i] < preview.pedals.axisCount;
                    available = calibrated[0] || calibrated[1] || calibrated[2];
                    settings::calibrateAuxiliaryPedals(preview, pedals, current);
                }
                auto meter = [](const char *name, float value, bool bipolar) {
                    char label[96];
                    std::snprintf(label, sizeof(label), "%s: %.3f", name, double(value));
                    ImGui::ProgressBar(std::clamp(bipolar ? (value + 1) / 2 : value, 0.0f, 1.0f), ImVec2(-1, 0), label);
                };
                if (available && primary) {
                    meter(preview.wheel ? "Steering" : "Left X", preview.axes[0], true);
                    meter("Left Y", preview.axes[1], true);
                    meter("Right X", preview.axes[2], true);
                    meter("Right Y", preview.axes[3], true);
                    meter(preview.wheel ? "Brake" : "Left trigger", preview.axes[4], false);
                    meter(preview.wheel ? "Accelerator" : "Right trigger", preview.axes[5], false);
                    if (preview.wheel)
                        meter("Clutch", preview.clutch, false);
                    ImGui::Text("Standardized buttons: 0x%08x", unsigned(preview.buttons));
                    if (ImGui::TreeNode("Before response curves and dead zones")) {
                        const auto &before = _profilePreview.uncalibrated;
                        for (int i = 0; i < 6; ++i)
                            ImGui::Text("Axis %d: %.3f -> %.3f", i, double(before.axes[i]), double(preview.axes[i]));
                        ImGui::Text("Clutch: %.3f -> %.3f", double(before.clutch), double(preview.clutch));
                        ImGui::TreePop();
                    }
                } else if (available) {
                    if (calibrated[0])
                        meter("Accelerator", preview.axes[5], false);
                    if (calibrated[1])
                        meter("Brake", preview.axes[4], false);
                    if (calibrated[2])
                        meter("Clutch", preview.clutch, false);
                } else {
                    ImGui::TextDisabled(primary ? "Preview unavailable." : "No calibrated pedal axes available.");
                }
                ImGui::TextDisabled(
                    "Preview uses the edited profile; gameplay arming and assignments are not applied.");
            }
            if (connected && primary && ImGui::TreeNode("Force feedback capabilities")) {
                // Explicit query only: do not repeatedly open haptic handles
                // every frame while the input monitor is visible.
                if (ImGui::Button("Inspect force feedback")) {
                    const auto caps = SdlSystem::inspectForceCapabilities(_monitorDevice);
                    // The result is displayed below via the persistent snapshot.
                    _forceCapabilityDevice = _monitorDevice;
                    _forceCapabilities = caps;
                }
                if (_forceCapabilityDevice == _monitorDevice) {
                    const auto &caps = _forceCapabilities;
                    auto report = [](const char *name, bool supported) {
                        ImGui::Text("%s: %s", name, supported ? "Supported" : "Not reported");
                    };
                    report("Rumble", caps.rumble);
                    report("Haptic device", caps.haptic);
                    report("Constant force", caps.constant);
                    report("Spring", caps.spring);
                    report("Damper", caps.damper);
                    report("Sine", caps.sine);
                    report("Square", caps.square);
                    report("Automatic centring", caps.autoCentre);
                    report("Hardware gain", caps.gain);
                    ImGui::Text("Effect slots: %d", caps.effectSlots);
                    if (!caps.connected)
                        ImGui::TextDisabled("Device unavailable during inspection.");
                    if (!caps.inspectionError.empty())
                        ImGui::TextWrapped("Inspection error: %s", caps.inspectionError.c_str());
                    ImGui::TextWrapped(
                        "Diagnostic pulse: keep hands clear of moving wheel parts. Release controls before testing.");
                    ImGui::BeginDisabled(_sys.forceTestActive() || (!caps.sine && !caps.rumble));
                    if (ImGui::Button("Test vibration (250 ms, max 10%)")) {
                        _forceTestMessage =
                            _sys.startForceTest(_monitorDevice, settings::controllerProfile(_config.values(section)));
                        _forceTestMessageDevice = _monitorDevice;
                    }
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    if (ImGui::Button("Stop test"))
                        _sys.stopForceTest();
                    if (_forceTestMessageDevice == _monitorDevice && !_forceTestMessage.empty())
                        ImGui::TextWrapped("%s", _forceTestMessage.c_str());
                    const auto history = _sys.forceReport(_monitorDevice);
                    if (!history.testStatus.empty())
                        ImGui::TextWrapped("%s", history.testStatus.c_str());
                    ImGui::SeparatorText("Live force-feedback recovery");
                    const char *channels[] = {"Constant force",     "Spring", "Damper",
                                              "Periodic vibration", "Rumble", "Automatic centring"};
                    if (!history.liveHandle) {
                        ImGui::TextDisabled("No active force handle. Session warnings below are historical.");
                    } else {
                        ImGui::Text("Haptic handle: %s", history.hapticOpen      ? "Open"
                                                         : history.hapticPending ? "Recovery pending"
                                                                                 : "Not open");
                        if (history.hapticPending) {
                            if (history.retrySuspended)
                                ImGui::TextWrapped(
                                    "Automatic reopening waits for armed gameplay input; diagnostic pulses do not reopen.");
                            if (history.hapticRetryMs)
                                ImGui::Text("Retry cooldown: %llu ms",
                                            static_cast<unsigned long long>(history.hapticRetryMs));
                            else
                                ImGui::TextDisabled("Cooldown elapsed; waiting for eligible gameplay polling.");
                        }
                        if (history.rumbleStopPending)
                            ImGui::TextWrapped("Rumble stop pending; new active motor commands are blocked.");
                        for (int i = 0; i < 6; ++i)
                            if (history.channelRetryMs[i])
                                ImGui::Text("%s retry cooldown: %llu ms", channels[i],
                                            static_cast<unsigned long long>(history.channelRetryMs[i]));
                        if (history.diagnosticHandle)
                            ImGui::TextDisabled("Diagnostic handle: bounded pulse only.");
                    }
                    ImGui::SeparatorText("Session force-feedback history");
                    ImGui::TextWrapped(
                        "Historical driver failures, not current effect state. Active force retries use 100–1600 ms backoff; stop requests bypass it.");
                    const char *warnings[] = {"Constant force",   "Spring",
                                              "Damper",           "Periodic vibration",
                                              "Rumble",           "Automatic centring",
                                              "Haptic open",      "Hardware gain",
                                              "Stop all haptics", "Stop automatic centring",
                                              "Stop rumble",      "Haptic handle recovery scheduled"};
                    if (!history.warnings)
                        ImGui::TextDisabled("No recorded driver warnings for this device.");
                    for (unsigned i = 0; i < 12; ++i)
                        if (history.warnings & (1u << i))
                            ImGui::TextWrapped("%s%s", warnings[i], i == 11 ? "" : ": failure reported");
                    ImGui::BeginDisabled(_sys.forceTestActive());
                    if (ImGui::Button("Clear diagnostic history")) {
                        _sys.clearForceReport(_monitorDevice);
                        if (_forceTestMessageDevice == _monitorDevice)
                            _forceTestMessage.clear();
                    }
                    ImGui::EndDisabled();
                }
                ImGui::TreePop();
            }
            if (connected && !primary)
                ImGui::TextDisabled("Auxiliary device: use standalone pedal calibration for a pedal set.");
            ImGui::BeginDisabled(!connected || raw.empty() || primary);
            if (ImGui::Button("Calibrate standalone pedals...")) {
                _calibrationStep = 0;
                _calibrationDevice = _monitorDevice;
                _calibrationValues.clear();
                _calibrationRest.clear();
                _calibrationError.clear();
                _calibrationSamples.reset();
                _calibrationSampleFrame = -1;
                ImGui::OpenPopup("Standalone pedal calibration");
            }
            ImGui::EndDisabled();
            if (ImGui::BeginPopupModal("Standalone pedal calibration", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                const char *steps[] = {"Release every pedal", "Press accelerator fully",
                                       "Release accelerator and press brake fully",
                                       "Release brake and press clutch fully (optional)", "Release every pedal again"};
                std::vector<float> sample;
                uint32_t held = 0;
                const bool ready = SdlSystem::inspectController(_calibrationDevice, sample, held) && !sample.empty();
                if (!ready || (_calibrationStep > 0 && sample.size() != _calibrationRest.size())) {
                    _calibrationStep = 0;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationError = "Device disconnected or axis layout changed. Restart with all pedals released.";
                }
                if (_calibrationStep < 5)
                    ImGui::TextWrapped("Step %d of 5: %s", _calibrationStep + 1, steps[_calibrationStep]);
                if (!_calibrationError.empty())
                    ImGui::TextWrapped("%s", _calibrationError.c_str());
                const int frame = ImGui::GetFrameCount();
                const bool sampling = ready && held == 0;
                if (!sampling || _calibrationSampleFrame != frame - 1 || _calibrationSampleStep != _calibrationStep)
                    _calibrationSamples.reset();
                _calibrationSampleFrame = frame;
                _calibrationSampleStep = _calibrationStep;
                if (sampling)
                    _calibrationSamples.sample(sample);
                const bool stable = sampling && _calibrationSamples.average(.04f, sample);
                if (_calibrationStep < 5 && sampling && !stable)
                    ImGui::TextDisabled("Hold controls steady for eight samples.");
                ImGui::BeginDisabled(!stable || _calibrationStep >= 5);
                if (ImGui::Button("Capture")) {
                    _calibrationError.clear();
                    if (_calibrationStep == 0) {
                        _calibrationRest = sample;
                        ++_calibrationStep;
                    } else if (_calibrationStep == 4) {
                        bool rested = true;
                        for (size_t i = 0; i < sample.size(); ++i)
                            rested &= std::abs(sample[i] - _calibrationRest[i]) < .10f;
                        if (rested)
                            ++_calibrationStep;
                        else
                            _calibrationError = "Release every pedal before finishing.";
                    } else {
                        int axis = -1;
                        int moved = 0;
                        for (size_t i = 0; i < sample.size(); ++i)
                            if (std::abs(sample[i] - _calibrationRest[i]) >= .20f) {
                                axis = static_cast<int>(i);
                                ++moved;
                            }
                        if (moved != 1)
                            _calibrationError = "Move only the requested pedal through its full travel.";
                        else {
                            const std::string name = _calibrationStep == 1   ? "accelerator"
                                                     : _calibrationStep == 2 ? "brake"
                                                                             : "clutch";
                            auto candidate = _calibrationValues;
                            candidate[name + "_axis"] = std::to_string(axis);
                            candidate[name + "_rest"] = std::to_string(_calibrationRest[axis]);
                            candidate[name + "_full"] = std::to_string(sample[axis]);
                            const auto parsed = settings::pedalProfile(candidate);
                            if (parsed.axis[_calibrationStep - 1] < 0 || parsed.axis[0] < 0 ||
                                (_calibrationStep >= 2 && parsed.axis[1] < 0))
                                _calibrationError =
                                    "Conflicting pedal axes. Combined pedals need opposite travel; clutch needs its own axis.";
                            else {
                                _calibrationValues = std::move(candidate);
                                ++_calibrationStep;
                            }
                        }
                    }
                }
                ImGui::EndDisabled();
                if (_calibrationStep == 3 && ImGui::Button("Skip clutch")) {
                    _calibrationValues["clutch_axis"] = "-1";
                    ++_calibrationStep;
                }
                if (_calibrationStep == 5) {
                    const auto parsed = settings::pedalProfile(_calibrationValues);
                    ImGui::Text("Accelerator axis: %d; brake: %d; clutch: %d", parsed.axis[0], parsed.axis[1],
                                parsed.axis[2]);
                    ImGui::BeginDisabled(!ready || held != 0 || parsed.axis[0] < 0 || parsed.axis[1] < 0);
                    if (ImGui::Button("Save pedal calibration")) {
                        const auto before = _config;
                        const auto destination = Config::engineSection("pedal-device:" + _calibrationDevice);
                        _config.removeSection(destination);
                        for (const auto &[key, value] : _calibrationValues)
                            _config.set(destination, key, value);
                        if (Error err = _config.save()) {
                            _config = before;
                            _calibrationError = err.message;
                        } else {
                            _calibrationStep = -1;
                            ImGui::CloseCurrentPopup();
                        }
                    }
                    ImGui::EndDisabled();
                }
                if (ImGui::Button("Restart")) {
                    _calibrationSamples.reset();
                    _calibrationStep = 0;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationError.clear();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) {
                    _calibrationStep = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            ImGui::BeginDisabled(!connected || raw.empty() || !primary);
            if (ImGui::Button("Calibrate wheel...")) {
                _calibrationStep = 0;
                _calibrationSteeringAxis = -1;
                _calibrationDevice = _monitorDevice;
                _calibrationProfile = _editingProfile;
                _calibrationValues.clear();
                _calibrationRest.clear();
                _calibrationError.clear();
                _calibrationSamples.reset();
                _calibrationSampleFrame = -1;
                ImGui::OpenPopup("Wheel calibration");
            }
            ImGui::EndDisabled();
            if (ImGui::BeginPopupModal("Wheel calibration", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                const char *steps[] = {"Centre wheel and release every pedal",
                                       "Turn fully left",
                                       "Turn fully right",
                                       "Centre wheel and release every pedal again",
                                       "Press accelerator fully",
                                       "Release accelerator and press brake fully",
                                       "Release brake and press clutch fully (optional)"};
                std::vector<float> sample;
                uint32_t ignored = 0;
                const bool ready = SdlSystem::inspectController(_calibrationDevice, sample, ignored) && !sample.empty();
                if (_calibrationStep < 7) {
                    ImGui::Text("Step %d of 7", _calibrationStep + 1);
                    ImGui::TextWrapped("%s", steps[std::clamp(_calibrationStep, 0, 6)]);
                } else {
                    ImGui::TextWrapped("Review measured ranges before saving.");
                }
                if (!ready) {
                    ImGui::TextDisabled("Device disconnected. Restart calibration after reconnecting.");
                    _calibrationStep = 0;
                    _calibrationSteeringAxis = -1;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationSamples.reset();
                    _calibrationError = "Device disconnected. Restart with controls at rest.";
                }
                if (!_calibrationError.empty())
                    ImGui::TextWrapped("%s", _calibrationError.c_str());
                const bool sameAxes = _calibrationStep == 0 || sample.size() == _calibrationRest.size();
                if (ready && !sameAxes) {
                    _calibrationStep = 0;
                    _calibrationSteeringAxis = -1;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationSamples.reset();
                    _calibrationError = "Axis layout changed. Restart with controls at rest.";
                }
                const int frame = ImGui::GetFrameCount();
                const bool sampling = ready && sameAxes && ignored == 0;
                if (!sampling || _calibrationSampleFrame != frame - 1 || _calibrationSampleStep != _calibrationStep)
                    _calibrationSamples.reset();
                _calibrationSampleFrame = frame;
                _calibrationSampleStep = _calibrationStep;
                if (sampling)
                    _calibrationSamples.sample(sample);
                const bool stable = sampling && _calibrationSamples.average(.04f, sample);
                if (_calibrationStep < 7 && sampling && !stable)
                    ImGui::TextDisabled("Hold controls steady for eight samples.");
                ImGui::BeginDisabled(!stable || _calibrationStep >= 7);
                if (ImGui::Button("Capture")) {
                    _calibrationError.clear();
                    auto moved = [&](int except) {
                        std::vector<int> axes;
                        for (size_t i = 0; i < sample.size() && i < _calibrationRest.size(); ++i)
                            if (int(i) != except && std::abs(sample[i] - _calibrationRest[i]) >= .20f)
                                axes.push_back(int(i));
                        return axes;
                    };
                    if (_calibrationStep == 0) {
                        _calibrationRest = sample;
                        ++_calibrationStep;
                    } else if (_calibrationStep == 1) {
                        const auto axes = moved(-1);
                        if (axes.size() != 1)
                            _calibrationError = "Move only the steering wheel through a sufficient range.";
                        else {
                            _calibrationSteeringAxis = axes.front();
                            _calibrationValues["steering_axis"] = std::to_string(_calibrationSteeringAxis);
                            _calibrationValues["steering_centre"] =
                                std::to_string(_calibrationRest[_calibrationSteeringAxis]);
                            _calibrationValues["steering_left"] = std::to_string(sample[_calibrationSteeringAxis]);
                            ++_calibrationStep;
                        }
                    } else if (_calibrationStep == 2) {
                        const auto axes = moved(-1);
                        const float centre = _calibrationRest[_calibrationSteeringAxis];
                        const float left = std::stof(_calibrationValues.at("steering_left"));
                        const float right = sample[_calibrationSteeringAxis];
                        if (axes.size() != 1 || axes.front() != _calibrationSteeringAxis ||
                            (left - centre) * (right - centre) >= 0 || std::abs(right - centre) < .20f)
                            _calibrationError =
                                "Turn the same wheel axis to the opposite endpoint; keep pedals released.";
                        else {
                            _calibrationValues["steering_right"] = std::to_string(right);
                            ++_calibrationStep;
                        }
                    } else if (_calibrationStep == 3) {
                        bool rested = true;
                        for (size_t i = 0; i < sample.size(); ++i)
                            rested &= std::abs(sample[i] - _calibrationRest[i]) < .10f;
                        if (!rested)
                            _calibrationError = "Return the wheel and all pedals to their initial resting positions.";
                        else {
                            _calibrationRest = sample;
                            _calibrationValues["steering_centre"] = std::to_string(sample[_calibrationSteeringAxis]);
                            ++_calibrationStep;
                        }
                    } else {
                        const auto axes = moved(_calibrationSteeringAxis);
                        if (axes.size() != 1 || std::abs(sample[_calibrationSteeringAxis] -
                                                         _calibrationRest[_calibrationSteeringAxis]) >= .10f)
                            _calibrationError =
                                "Move only the requested pedal; centre steering and release the other pedals.";
                        else {
                            const int best = axes.front();
                            const std::string pedal = _calibrationStep == 4   ? "accelerator"
                                                      : _calibrationStep == 5 ? "brake"
                                                                              : "clutch";
                            const bool sharesAccelerator =
                                _calibrationStep > 4 &&
                                _calibrationValues.at("accelerator_axis") == std::to_string(best);
                            const bool sharesBrake =
                                _calibrationStep == 6 && _calibrationValues.at("brake_axis") == std::to_string(best);
                            if (_calibrationStep == 6 && (sharesAccelerator || sharesBrake))
                                _calibrationError = "The clutch needs its own independent axis.";
                            else if (_calibrationStep == 5 && sharesAccelerator &&
                                     (sample[best] - _calibrationRest[best]) *
                                             (std::stof(_calibrationValues.at("accelerator_full")) -
                                              _calibrationRest[best]) >=
                                         0)
                                _calibrationError =
                                    "Combined pedals must travel in opposite directions from their shared rest.";
                            else {
                                _calibrationValues[pedal + "_axis"] = std::to_string(best);
                                _calibrationValues[pedal + "_rest"] = std::to_string(_calibrationRest[best]);
                                _calibrationValues[pedal + "_full"] = std::to_string(sample[best]);
                                _calibrationValues[pedal + "_calibrated"] = "1";
                                ++_calibrationStep;
                            }
                        }
                    }
                }
                ImGui::EndDisabled();
                if (_calibrationStep == 6 && ImGui::Button("Skip clutch")) {
                    _calibrationValues["clutch_calibrated"] = "0";
                    _calibrationValues["clutch_axis"] = "-1";
                    ++_calibrationStep;
                }
                if (_calibrationStep >= 7) {
                    const float left = std::stof(_calibrationValues.at("steering_left"));
                    const float centre = std::stof(_calibrationValues.at("steering_centre"));
                    const float right = std::stof(_calibrationValues.at("steering_right"));
                    const bool valid = std::abs(centre - left) >= .05f && std::abs(right - centre) >= .05f &&
                                       (centre - left) * (right - centre) > 0;
                    if (!valid)
                        _calibrationError = "Steering endpoints are invalid. Restart calibration.";
                    ImGui::Text("Steering axis: %d", _calibrationSteeringAxis);
                    ImGui::Text("Accelerator axis: %s", _calibrationValues.at("accelerator_axis").c_str());
                    ImGui::Text("Brake axis: %s", _calibrationValues.at("brake_axis").c_str());
                    ImGui::Text("Clutch axis: %s", _calibrationValues.at("clutch_axis").c_str());
                    ImGui::BeginDisabled(!valid || !ready || !sameAxes);
                    if (ImGui::Button("Save calibration")) {
                        if (left > right) {
                            std::swap(_calibrationValues["steering_left"], _calibrationValues["steering_right"]);
                            _calibrationValues["invert_steering"] = "1";
                        } else
                            _calibrationValues["invert_steering"] = "0";
                        _calibrationValues["combined_pedals"] =
                            _calibrationValues["accelerator_axis"] == _calibrationValues["brake_axis"] ? "1" : "0";
                        const auto before = _config;
                        const auto destination = Config::engineSection("controller-profile:" + _calibrationProfile);
                        for (const auto &[key, value] : _calibrationValues)
                            _config.set(destination, key, value);
                        if (Error err = _config.save()) {
                            _config = before;
                            _calibrationError = err.message;
                        } else {
                            _calibrationStep = -1;
                            ImGui::CloseCurrentPopup();
                        }
                    }
                    ImGui::EndDisabled();
                }
                ImGui::SameLine();
                if (ImGui::Button("Restart")) {
                    _calibrationSamples.reset();
                    _calibrationStep = 0;
                    _calibrationSteeringAxis = -1;
                    _calibrationRest.clear();
                    _calibrationValues.clear();
                    _calibrationError.clear();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) {
                    _calibrationStep = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            if (ImGui::Button("Reset calibration")) {
                _config.removeSection(section);
                _config.set(section, "dead_zone", "0");
                changed = true;
            }
            if (changed)
                if (Error err = _config.save())
                    _status = err.message;
            if (ImGui::Button("Delete profile..."))
                ImGui::OpenPopup("Delete controller profile?");
            if (ImGui::BeginPopupModal("Delete controller profile?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextWrapped("Assignments to this profile will use neutral defaults.");
                if (ImGui::Button("Delete")) {
                    names.erase(std::remove(names.begin(), names.end(), _editingProfile), names.end());
                    _config.removeSection(section);
                    _config.set(Config::kGlobalSection, "controller_profiles", encodeCollections(names));
                    _editingProfile.clear();
                    if (Error err = _config.save())
                        _status = err.message;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
        }
    }
    ImGui::End();
}

void Launcher::drawAssignedInputMonitor() {
    if (!_assignedMonitorOpen) {
        _assignedPreview[0] = {};
        _assignedPreview[1] = {};
        return;
    }
    if (!_config.hasSection(_assignedMonitorTarget)) {
        _assignedMonitorOpen = false;
        return;
    }
    const auto effective = _config.settingsFor(_assignedMonitorTarget);
    auto setting = [&](const char *key) {
        const auto it = effective.find(key);
        return it == effective.end() ? std::string{} : it->second;
    };
    const auto primary = SdlSystem::controllerDevices();
    const auto all = SdlSystem::controllerDevices(true);
    std::string keys[2] = {setting(settings::kControllerDevice), setting(settings::kSecondControllerDevice)};
    const bool automatic[2] = {keys[0].empty() || keys[0] == "auto", keys[1].empty() || keys[1] == "auto"};
    auto available = [&](const std::string &key) {
        return std::any_of(primary.begin(), primary.end(), [&](const auto &d) { return d.first == key; });
    };
    // Resolve explicit assignments first; automatic choices are only a preview
    // of startup selection and never modify the saved preferences.
    for (int player = 0; player < 2; ++player) {
        if (!automatic[player])
            continue;
        const auto preferred =
            _config.get(_assignedMonitorTarget, player ? "last_auto_controller_2" : "last_auto_controller", "");
        const auto other = keys[1 - player];
        keys[player].clear();
        if (preferred != other && available(preferred))
            keys[player] = preferred;
        if (keys[player].empty())
            for (const auto &d : primary)
                if (d.first != other) {
                    keys[player] = d.first;
                    break;
                }
    }
    if (!keys[0].empty() && keys[0] == keys[1] && keys[0] != "disabled")
        keys[1].clear();
    ImGui::SetNextWindowSize(
        ImVec2(layout::dialogExtent(560 * ImGui::GetStyle().FontScaleDpi, ImGui::GetMainViewport()->WorkSize.x),
               layout::dialogExtent(650 * ImGui::GetStyle().FontScaleDpi, ImGui::GetMainViewport()->WorkSize.y)),
        ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Assigned controller monitor", &_assignedMonitorOpen)) {
        ImGui::TextWrapped(
            "Saved game settings. Automatic selections are estimates. Reconnect readiness shows whether the current sample could arm; it is not live gameplay arming state. Force effects are not applied.");
        GamepadState samples[2];
        input::BindingAliases aliases;
        for (int player = 0; player < 2; ++player) {
            ImGui::PushID(player);
            ImGui::SeparatorText(player ? "Player 2" : "Player 1");
            const auto profileName =
                setting(player ? settings::kSecondControllerProfile : settings::kControllerProfile);
            const auto profile = profileName.empty() || profileName == "default"
                                     ? settings::ControllerProfile{}
                                     : settings::controllerProfile(
                                           _config.values(Config::engineSection("controller-profile:" + profileName)));
            ImGui::Text("Profile: %s", profileName.empty() ? "Game defaults" : profileName.c_str());
            auto &sample = samples[player];
            const bool primaryConnected =
                SdlSystem::previewController(keys[player], profile, sample, _assignedPreview[player]);
            auto label = [&](const std::string &key) {
                for (const auto &d : all)
                    if (d.first == key)
                        return d.second;
                return key.empty() ? std::string("Unavailable") : key;
            };
            ImGui::TextWrapped("Primary: %s%s", label(keys[player]).c_str(),
                               automatic[player] ? " (automatic preview)" : "");
            if (!primaryConnected)
                ImGui::TextDisabled("Primary input unavailable or disabled.");
            else
                ImGui::TextDisabled("Reconnect readiness: %s", settings::controllerNeutralForArming(sample)
                                                                   ? "Neutral; ready to arm"
                                                                   : "Release buttons and calibrated controls");
            const auto pedalKey = setting(settings::kPedalDevice[player]);
            settings::PedalProfile pedalProfile;
            for (int role = 0; role < 2; ++role) {
                const auto key = role ? setting(settings::kShifterDevice[player]) : pedalKey;
                auto &aux = role ? sample.shifter : sample.pedals;
                int assignments = 0;
                for (int other = 0; other < 2; ++other)
                    for (const auto *k : {settings::kPedalDevice[other], settings::kShifterDevice[other]})
                        if (setting(k) == key)
                            ++assignments;
                const bool enabled = !key.empty() && key != "auto" && key != "disabled";
                if (!role && enabled)
                    pedalProfile = settings::pedalProfile(_config.values(Config::engineSection("pedal-device:" + key)));
                std::vector<float> raw;
                uint32_t buttons = 0;
                aux.connected = enabled && assignments == 1 && !available(key) &&
                                SdlSystem::inspectController(key, raw, buttons, &aux.deviceInstance);
                aux.inputReady = aux.connected; // Preview, not the gameplay arming latch.
                ImGui::TextWrapped("%s: %s", role ? "Shifter" : "Pedals", label(key).c_str());
                if (aux.connected) {
                    aux.axisCount = static_cast<int>(std::min(raw.size(), size_t(32)));
                    for (int i = 0; i < aux.axisCount; ++i)
                        aux.axes[i] = raw[i];
                    aux.buttons = buttons;
                    ImGui::Text("Physical buttons: 0x%08x", unsigned(buttons));
                    ImGui::TextDisabled("Reconnect readiness: %s",
                                        settings::auxiliaryNeutralForArming(aux, role ? nullptr : &pedalProfile)
                                            ? "Neutral; ready to arm"
                                            : "Release buttons and calibrated pedals");
                    if (role)
                        ImGui::TextDisabled("Shifter readiness checks buttons only.");
                    if (role)
                        for (int i = 0; i < aux.axisCount; ++i)
                            ImGui::Text("Axis %d: %.3f", i, double(aux.axes[i]));
                } else if (enabled) {
                    ImGui::TextDisabled(assignments != 1 ? "Duplicate assignment; inactive."
                                                         : "Device unavailable or ineligible.");
                }
            }
            settings::calibrateAuxiliaryPedals(sample, pedalProfile, profile);
            const GamepadState calibrated = sample;
            // Match the runtime filter, but never mutate the backend's gameplay history.
            auto filterSettings = effective;
            if (!profileName.empty() && profileName != "default")
                for (const auto &[key, value] :
                     _config.values(Config::engineSection("controller-profile:" + profileName)))
                    filterSettings["profile." + key] = value;
            if (!pedalKey.empty() && pedalKey != "disabled" && pedalKey != "auto")
                for (const auto &[key, value] : _config.values(Config::engineSection("pedal-device:" + pedalKey)))
                    filterSettings["pedal." + key] = value;
            const int frame = ImGui::GetFrameCount();
            auto &filter = _assignedFilter[player];
            if (_assignedFilterFrame[player] != frame - 1 || _assignedFilterSettings[player] != filterSettings)
                filter.reset();
            _assignedFilterFrame[player] = frame;
            _assignedFilterSettings[player] = std::move(filterSettings);
            filter.update(sample, profile.analogueSmoothing, SDL_GetTicks(), true);
            ImGui::TextDisabled("Analogue smoothing: %.0f%% (preview)", double(profile.analogueSmoothing * 100));
            if (primaryConnected) {
                const auto mapped = SdlSystem::primaryBindingAliases(keys[player], player, profile, pedalProfile);
                aliases.insert(aliases.end(), mapped.begin(), mapped.end());
            }
            const std::string suffix = player ? "2:" : ":";
            const std::string standard[] = {"axis" + suffix + "5+", "axis" + suffix + "4+",
                                            player ? "clutch:2" : "clutch:1"};
            for (int i = 0; i < 3; ++i)
                if (sample.pedals.connected && pedalProfile.axis[i] >= 0 &&
                    pedalProfile.axis[i] < sample.pedals.axisCount)
                    input::addPedalAliases(aliases, standard[i],
                                           "pedalaxis" + suffix + std::to_string(pedalProfile.axis[i]),
                                           pedalProfile.rest[i], pedalProfile.full[i]);
            auto meter = [](const char *name, float value, bool bipolar) {
                char text[80];
                std::snprintf(text, sizeof(text), "%s: %.3f", name, double(value));
                ImGui::ProgressBar(std::clamp(bipolar ? (value + 1) / 2 : value, 0.0f, 1.0f), ImVec2(-1, 0), text);
            };
            meter(sample.wheel ? "Steering" : "Left X", sample.axes[0], true);
            if (!sample.wheel) {
                meter("Left Y", sample.axes[1], true);
                meter("Right X", sample.axes[2], true);
                meter("Right Y", sample.axes[3], true);
            }
            meter("Brake / left trigger", sample.axes[4], false);
            meter("Accelerator / right trigger", sample.axes[5], false);
            meter("Clutch", sample.clutch, false);
            const auto transmission = settings::transmissionProfile(effective, player);
            if (transmission.mode == settings::TransmissionMode::kHPattern) {
                const auto selection = settings::selectedGear(transmission, sample.shifter, 8);
                ImGui::Text("Transmission: H-pattern");
                if (!selection.valid)
                    ImGui::TextDisabled("Gear request: invalid or unavailable");
                else if (selection.gear == 0)
                    ImGui::Text("Gear request: Neutral");
                else if (selection.gear < 0)
                    ImGui::Text("Gear request: Reverse");
                else
                    ImGui::Text("Gear request: %d", selection.gear);
                if (transmission.clutchRequired)
                    ImGui::Text("Clutch gate: %s (%.0f%% required)",
                                sample.clutch >= transmission.clutchThreshold ? "Threshold met" : "Below threshold",
                                double(transmission.clutchThreshold * 100));
                ImGui::TextDisabled(
                    "Selector preview only; vehicle gear limits, speed and runtime arming are not simulated.");
            } else
                ImGui::Text("Transmission: %s", transmission.mode == settings::TransmissionMode::kSequential
                                                    ? "Sequential"
                                                    : "Game defaults");
            ImGui::Text("Standardized buttons: 0x%08x", unsigned(sample.buttons));
            if ((primaryConnected || sample.pedals.connected) && ImGui::TreeNode("Calibrated versus filtered output")) {
                ImGui::TextDisabled("Primary raw / calibrated incl. pedals / filtered");
                const auto &before = _assignedPreview[player].uncalibrated;
                for (int i = 0; i < 6; ++i) {
                    if (primaryConnected)
                        ImGui::Text("Axis %d: %.3f / %.3f / %.3f", i, double(before.axes[i]),
                                    double(calibrated.axes[i]), double(sample.axes[i]));
                    else
                        ImGui::Text("Axis %d: -- / %.3f / %.3f", i, double(calibrated.axes[i]), double(sample.axes[i]));
                }
                ImGui::Text("Clutch: %.3f (unfiltered)", double(sample.clutch));
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        const auto *meta = findEngine(_config.get(_assignedMonitorTarget, "engine"));
        const auto gameId = _config.get(_assignedMonitorTarget, "gameid");
        if (meta && meta->gameplayCapabilities(gameId).actionBindings &&
            ImGui::CollapsingHeader("Live action preview", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::TextWrapped(
                "Polled controller bindings use the filtered preview values. Keyboard, mouse, legacy joystick events and native game controls are not simulated. Each context is previewed separately.");
            const auto actions = meta->inputActions(gameId);
            const auto caps = meta->gameplayCapabilities(gameId);
            if (caps.joystickEventMode == JoystickEventMode::kNormalized)
                for (int player = 0; player < std::clamp(caps.joystickEventPlayers, 1, 2); ++player)
                    input::addNormalizedEventAliases(aliases, player);
            auto tokensFor = [&](const InputAction &action) {
                const auto it = effective.find("binding." + action.context + "." + action.id);
                return it == effective.end() ? action.defaultBindings : input::bindings(it->second);
            };
            auto polled = [](const std::string &token) {
                return token.starts_with("pad:") || token.starts_with("pad2:") || token.starts_with("axis:") ||
                       token.starts_with("axis2:") || token.starts_with("physical:") ||
                       token.starts_with("physical2:") || token.starts_with("physicalaxis:") ||
                       token.starts_with("physicalaxis2:") || token.starts_with("pedal") ||
                       token.starts_with("shifter") || token.starts_with("clutch:");
            };
            input::Resolver resolver;
            resolver.configure(actions, effective);
            resolver.setBindingAliases(aliases);
            std::set<std::string> contexts;
            for (const auto &action : actions)
                contexts.insert(action.context);
            for (const auto &context : contexts) {
                ImGui::PushID(context.c_str());
                ImGui::SeparatorText(context.c_str());
                resolver.setContext(context);
                for (int player = 0; player < 2; ++player)
                    resolver.controller(player, &samples[player]);
                for (const auto &action : actions) {
                    if (action.context != context)
                        continue;
                    const auto tokens = tokensFor(action);
                    const bool observable = std::any_of(tokens.begin(), tokens.end(), polled);
                    const float value = resolver.value(action.id);
                    ImGui::PushID(action.id.c_str());
                    if (observable) {
                        char caption[128];
                        std::snprintf(caption, sizeof(caption), "%s: %.3f", action.label.c_str(), double(value));
                        ImGui::ProgressBar(std::clamp(std::abs(value), 0.0f, 1.0f), ImVec2(-1, 0), caption);
                    } else {
                        ImGui::TextDisabled("%s: %s", action.label.c_str(),
                                            tokens.empty() ? "No declared bindings" : "Event input not previewed");
                    }
                    for (const auto &other : actions) {
                        if (&other == &action || !input::actionsConflict(action, other))
                            continue;
                        const auto otherTokens = tokensFor(other);
                        if (std::any_of(tokens.begin(), tokens.end(), [&](const auto &token) {
                                return std::any_of(otherTokens.begin(), otherTokens.end(), [&](const auto &candidate) {
                                    return input::bindingsConflict(token, candidate, aliases);
                                });
                            }))
                            ImGui::TextWrapped("Binding overlap: %s", other.label.c_str());
                    }
                    ImGui::PopID();
                }
                ImGui::PopID();
            }
        }
    }
    ImGui::End();
}

void Launcher::drawInputBindings() {
    auto disarm = [&] {
        _bindingPhysicalArmed = false;
        _bindingBaseline.clear();
        _bindingBaselineButtons = 0;
        _bindingModifierCandidate = 0;
    };
    auto cancelCapture = [&] {
        disarm();
        _bindingCapture.clear();
        _bindingPhysicalCapture = false;
    };
    if (!_inputBindingsOpen) {
        cancelCapture();
        return;
    }
    const auto *meta = findEngine(_config.get(_bindingsTarget, "engine"));
    const auto gameId = _config.get(_bindingsTarget, "gameid");
    if (!_config.hasSection(_bindingsTarget) || !meta || !meta->gameplayCapabilities(gameId).actionBindings) {
        _inputBindingsOpen = false;
        cancelCapture();
        return;
    }
    const auto actions = meta->inputActions(gameId);
    const auto effective = _config.settingsFor(_bindingsTarget);
    auto setting = [&](const char *key) {
        const auto it = effective.find(key);
        return it == effective.end() ? std::string{} : it->second;
    };
    input::BindingAliases aliases;
    for (int player = 0; player < 2; ++player) {
        const auto device = setting(settings::kPedalDevice[player]);
        settings::PedalProfile profile;
        const auto primary = setting(player ? settings::kSecondControllerDevice : settings::kControllerDevice);
        const auto profileName = setting(player ? settings::kSecondControllerProfile : settings::kControllerProfile);
        const auto primaryProfile = profileName.empty() || profileName == "default"
                                        ? settings::ControllerProfile{}
                                        : settings::controllerProfile(_config.values(
                                              Config::engineSection("controller-profile:" + profileName)));
        int assignments = 0;
        for (int other = 0; other < 2; ++other)
            for (const auto *key : {settings::kPedalDevice[other], settings::kShifterDevice[other]})
                if (setting(key) == device)
                    ++assignments;
        if (!device.empty() && device != "disabled" && device != "auto" && assignments == 1)
            profile = settings::pedalProfile(_config.values(Config::engineSection("pedal-device:" + device)));
        const auto primaryAliases = SdlSystem::primaryBindingAliases(primary, player, primaryProfile, profile);
        aliases.insert(aliases.end(), primaryAliases.begin(), primaryAliases.end());
        const std::string axis = player ? "axis2:" : "axis:";
        const std::string raw = player ? "pedalaxis2:" : "pedalaxis:";
        const std::string standard[] = {axis + "5+", axis + "4+", player ? "clutch:2" : "clutch:1"};
        for (int pedal = 0; pedal < 3; ++pedal)
            if (profile.axis[pedal] >= 0)
                input::addPedalAliases(aliases, standard[pedal], raw + std::to_string(profile.axis[pedal]),
                                       profile.rest[pedal], profile.full[pedal]);
    }
    const auto capabilities = meta->gameplayCapabilities(gameId);
    const bool normalizedEvents = capabilities.joystickEventMode == JoystickEventMode::kNormalized;
    const bool unknownEvents = capabilities.joystickEventMode == JoystickEventMode::kUnspecified;
    if (normalizedEvents)
        for (int player = 0; player < std::clamp(capabilities.joystickEventPlayers, 1, 2); ++player)
            input::addNormalizedEventAliases(aliases, player);
    input::BindingAliases eventAliases = aliases;
    if (unknownEvents)
        for (int player = 0; player < 2; ++player)
            input::addNormalizedEventAliases(eventAliases, player);
    const auto transmission = settings::transmissionProfile(effective, 0);
    auto reserved = [&](const InputAction &action) {
        return _config.get(_bindingsTarget, "engine") == "nfs" &&
               settings::transmissionReservesButton(transmission, action.id);
    };
    auto keyFor = [](const InputAction &action) { return "binding." + action.context + "." + action.id; };
    auto binding = [&](const InputAction &action) {
        const auto it = _pendingBindings.find(keyFor(action));
        if (it != _pendingBindings.end())
            return it->second;
        return input::encodeBindings(action.defaultBindings);
    };
    auto assign = [&](const std::string &value) {
        const auto selected =
            std::find_if(actions.begin(), actions.end(), [&](const auto &a) { return keyFor(a) == _bindingCapture; });
        if (selected == actions.end())
            return;
        _bindingErrorFor = _bindingCapture;
        if (reserved(*selected)) {
            cancelCapture();
            _bindingError = "This virtual button is reserved by H-pattern transmission mode.";
            return;
        }
        if (!input::validBinding(value)) {
            _bindingError = "Unsupported input.";
            return;
        }
        // With the inputs the game takes as the same one.
        const auto group = input::boundWith(*selected, value);
        auto name = [](const std::string &token) { return token.starts_with("key:") ? token.substr(4) : token; };
        for (const auto &other : actions) {
            const auto tokens = input::bindings(binding(other));
            if (reserved(other) || keyFor(other) == _bindingCapture || !input::actionsConflict(other, *selected))
                continue;
            for (const auto &member : group)
                if (std::any_of(tokens.begin(), tokens.end(),
                                [&](const auto &token) { return input::bindingsConflict(token, member, aliases); })) {
                    _bindingError = name(member) + (member == value ? "" : " (bound with " + name(value) + ")") +
                                    " is already assigned to " + other.label +
                                    ". Remove it there first, or choose another input.";
                    return;
                }
        }
        auto tokens = input::bindings(binding(*selected));
        if (selected->oneBinding)
            tokens.clear();
        for (const auto &member : group)
            if (std::none_of(tokens.begin(), tokens.end(),
                             [&](const auto &token) { return input::bindingsConflict(token, member, aliases); }) &&
                tokens.size() < 32)
                tokens.push_back(member);
        _pendingBindings[_bindingCapture] = input::encodeBindings(tokens);
        cancelCapture();
        _bindingError.clear();
    };
    ImGui::SetNextWindowSize(
        ImVec2(layout::dialogExtent(560 * ImGui::GetStyle().FontScaleDpi, ImGui::GetMainViewport()->WorkSize.x),
               layout::dialogExtent(500 * ImGui::GetStyle().FontScaleDpi, ImGui::GetMainViewport()->WorkSize.y)),
        ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Game controls", &_inputBindingsOpen)) {
        ImGui::TextWrapped(
            "Add alternative bindings with a key or controller button, or choose an input from the list. Escape cancels capture.");
        if (capabilities.nativeControls == NativeControls::kLauncherOnly)
            ImGui::TextWrapped("The game has no key settings of its own: its controls are the ones set here.");
        else if (capabilities.nativeControls == NativeControls::kLimited)
            ImGui::TextWrapped("The game's own key settings can't follow these. %s",
                               capabilities.nativeControlsNotice.c_str());
        const bool captureFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        if (!_bindingCapture.empty() && (!captureFocused || ImGui::IsKeyPressed(ImGuiKey_Escape, false))) {
            cancelCapture();
            _bindingError.clear();
        }
        if (_bindingPhysicalCapture && !_bindingCapture.empty()) {
            ImGui::TextWrapped(
                "Choose a player and its assigned device. Release all buttons, rest the axes, then arm capture.");
            const int previousPlayer = _bindingPlayer;
            const int previousRole = _bindingRole;
            ImGui::RadioButton("Player 1", &_bindingPlayer, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Player 2", &_bindingPlayer, 1);
            ImGui::RadioButton("Primary", &_bindingRole, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Pedals", &_bindingRole, 1);
            ImGui::SameLine();
            ImGui::RadioButton("Shifter", &_bindingRole, 2);
            if (previousPlayer != _bindingPlayer || previousRole != _bindingRole) {
                disarm();
                _bindingDevice.clear();
                _bindingError.clear();
            }
            const auto merged = _config.settingsFor(_bindingsTarget);
            auto assigned = [&](const char *key) {
                const auto it = merged.find(key);
                return it == merged.end() ? std::string{} : it->second;
            };
            const auto primary = SdlSystem::controllerDevices();
            auto devices = _bindingRole ? SdlSystem::controllerDevices(true) : primary;
            if (_bindingRole)
                devices.erase(std::remove_if(devices.begin(), devices.end(),
                                             [&](const auto &device) {
                                                 return std::any_of(primary.begin(), primary.end(), [&](const auto &p) {
                                                     return p.first == device.first;
                                                 });
                                             }),
                              devices.end());
            const std::string assignment = assigned(_bindingRole == 1   ? settings::kPedalDevice[_bindingPlayer]
                                                    : _bindingRole == 2 ? settings::kShifterDevice[_bindingPlayer]
                                                    : _bindingPlayer    ? settings::kSecondControllerDevice
                                                                        : settings::kControllerDevice);
            const bool automatic = !_bindingRole && (assignment.empty() || assignment == "auto");
            const bool disabled =
                assignment == "disabled" || (_bindingRole && (assignment.empty() || assignment == "auto"));
            int duplicates = 0;
            if (_bindingRole && !disabled)
                for (int player = 0; player < 2; ++player)
                    for (const auto *key : {settings::kPedalDevice[player], settings::kShifterDevice[player]})
                        if (assigned(key) == assignment)
                            ++duplicates;
            if (!automatic && _bindingDevice != assignment) {
                _bindingDevice = assignment;
                disarm();
            }
            std::string label = "Choose device";
            for (const auto &[id, name] : devices)
                if (id == _bindingDevice)
                    label = name;
            ImGui::BeginDisabled(!automatic);
            if (ImGui::BeginCombo("Capture device", label.c_str())) {
                for (const auto &[id, name] : devices)
                    if (ImGui::Selectable((name + "##" + id).c_str(), id == _bindingDevice)) {
                        _bindingDevice = id;
                        disarm();
                        _bindingError.clear();
                    }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
            if (automatic)
                ImGui::TextDisabled(
                    "Automatic assignment may select another device. Assign this device explicitly for reliable raw bindings.");
            else if (disabled)
                ImGui::TextDisabled("This device role is disabled in controller assignments.");
            else if (duplicates > 1)
                ImGui::TextDisabled("This auxiliary device is assigned more than once. Resolve the duplicate first.");
            std::vector<float> axes;
            uint32_t buttons = 0;
            const bool eligible = std::any_of(devices.begin(), devices.end(),
                                              [&](const auto &device) { return device.first == _bindingDevice; });
            const bool connected =
                !disabled && duplicates <= 1 && eligible && SdlSystem::inspectController(_bindingDevice, axes, buttons);
            const std::string suffix = _bindingPlayer ? "2:" : ":";
            const std::string buttonPrefix = (_bindingRole == 1   ? "pedalbutton"
                                              : _bindingRole == 2 ? "shifterbutton"
                                                                  : "physical") +
                                             suffix;
            const std::string axisPrefix = (_bindingRole == 1   ? "pedalaxis"
                                            : _bindingRole == 2 ? "shifteraxis"
                                                                : "physicalaxis") +
                                           suffix;
            if (_bindingPhysicalArmed && (!connected || axes.size() != _bindingBaseline.size())) {
                disarm();
                _bindingError = "Device disconnected or changed. Re-arm after reconnecting.";
            }
            ImGui::BeginDisabled(!connected || buttons != 0);
            if (ImGui::Button(_bindingPhysicalArmed ? "Re-arm physical capture" : "Arm physical capture")) {
                _bindingBaseline = axes;
                _bindingBaselineButtons = buttons;
                _bindingPhysicalArmed = true;
                _bindingError.clear();
            }
            ImGui::EndDisabled();
            if (_bindingPhysicalArmed && connected) {
                ImGui::TextDisabled("Armed: move one axis or press one button.");
                const uint32_t pressed = buttons & ~_bindingBaselineButtons;
                int button = -1;
                int axis = -1;
                int buttonCount = 0;
                int axisCount = 0;
                for (int i = 0; i < 32; ++i)
                    if (pressed & (1u << i)) {
                        button = i;
                        ++buttonCount;
                    }
                for (size_t i = 0; i < axes.size(); ++i)
                    if (std::abs(axes[i] - _bindingBaseline[i]) > .35f) {
                        axis = static_cast<int>(i);
                        ++axisCount;
                    }
                if (buttonCount + axisCount > 1) {
                    disarm();
                    _bindingError = "Multiple inputs moved. Release them and re-arm to capture one input.";
                } else if (buttonCount == 1) {
                    assign(buttonPrefix + std::to_string(button));
                    if (!_bindingCapture.empty())
                        disarm();
                } else if (axisCount == 1) {
                    // Raw axis tokens are relative to zero, not a pedal's resting
                    // endpoint. Reject movements which cannot represent an
                    // inactive-at-rest direction with the current token format.
                    const bool positive = axes[axis] > _bindingBaseline[axis];
                    const float rest = positive ? _bindingBaseline[axis] : -_bindingBaseline[axis];
                    const float active = positive ? axes[axis] : -axes[axis];
                    if (rest > .1f || active < .5f) {
                        disarm();
                        _bindingError =
                            "This axis does not reach an inactive-at-rest raw direction. Use its calibrated pedal or clutch binding.";
                    } else {
                        assign(axisPrefix + std::to_string(axis) + (positive ? "+" : "-"));
                        if (!_bindingCapture.empty())
                            disarm();
                    }
                }
            }
            if (ImGui::Button("Cancel physical capture")) {
                cancelCapture();
                _bindingError.clear();
            }
        }
        if (!_bindingPhysicalCapture && !_bindingCapture.empty() &&
            ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            {
                // A modifier by itself is captured on release, allowing
                // Ctrl/Shift/Alt to be pressed before the chord's main key.
                auto modifier = [](ImGuiKey k) {
                    return k == ImGuiKey_LeftShift || k == ImGuiKey_RightShift || k == ImGuiKey_LeftCtrl ||
                           k == ImGuiKey_RightCtrl || k == ImGuiKey_LeftAlt || k == ImGuiKey_RightAlt;
                };
                if (_bindingModifierCandidate &&
                    ImGui::IsKeyReleased(static_cast<ImGuiKey>(_bindingModifierCandidate))) {
                    const auto candidate = static_cast<ImGuiKey>(_bindingModifierCandidate);
                    _bindingModifierCandidate = 0;
                    assign(std::string("key:") + ImGui::GetKeyName(candidate));
                }
                if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                    assign("mouse:right");
                else if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle))
                    assign("mouse:middle");
                else if (ImGui::GetIO().MouseWheel != 0)
                    assign(ImGui::GetIO().MouseWheel > 0 ? "wheel:up" : "wheel:down");
                for (int i = ImGuiKey_NamedKey_BEGIN; i < ImGuiKey_NamedKey_END; ++i) {
                    const auto k = static_cast<ImGuiKey>(i);
                    if (_bindingCapture.empty() || !ImGui::IsKeyPressed(k, false))
                        continue;
                    if (modifier(k)) {
                        _bindingModifierCandidate = i;
                        continue;
                    }
                    if ((k >= ImGuiKey_A && k <= ImGuiKey_Z) || (k >= ImGuiKey_0 && k <= ImGuiKey_9) ||
                        (k >= ImGuiKey_F1 && k <= ImGuiKey_F12) || (k >= ImGuiKey_Keypad0 && k <= ImGuiKey_Keypad9) ||
                        k == ImGuiKey_Space || k == ImGuiKey_Enter || k == ImGuiKey_Tab || k == ImGuiKey_Backspace ||
                        k == ImGuiKey_UpArrow || k == ImGuiKey_DownArrow || k == ImGuiKey_LeftArrow ||
                        k == ImGuiKey_RightArrow || k == ImGuiKey_LeftShift || k == ImGuiKey_RightShift ||
                        k == ImGuiKey_LeftCtrl || k == ImGuiKey_RightCtrl || k == ImGuiKey_LeftAlt ||
                        k == ImGuiKey_RightAlt || k == ImGuiKey_Comma || k == ImGuiKey_Period || k == ImGuiKey_Minus ||
                        k == ImGuiKey_Equal || k == ImGuiKey_Slash || k == ImGuiKey_LeftBracket ||
                        k == ImGuiKey_RightBracket || k == ImGuiKey_Home || k == ImGuiKey_End || k == ImGuiKey_PageUp ||
                        k == ImGuiKey_PageDown || k == ImGuiKey_Insert || k == ImGuiKey_Delete ||
                        (k >= ImGuiKey_GamepadFaceLeft && k <= ImGuiKey_GamepadR3)) {
                        if (k == ImGuiKey_F11 || k == ImGuiKey_F12 || (k == ImGuiKey_F5 && ImGui::GetIO().KeyCtrl) ||
                            (k == ImGuiKey_Enter && ImGui::GetIO().KeyAlt)) {
                            _bindingError = "Reserved frontend shortcut.";
                            break;
                        }
                        _bindingModifierCandidate = 0;
                        const bool pad = k >= ImGuiKey_GamepadFaceLeft && k <= ImGuiKey_GamepadR3;
                        std::string value = pad ? "pad:" : "key:";
                        if (!pad) {
                            if (ImGui::GetIO().KeyCtrl && k != ImGuiKey_LeftCtrl && k != ImGuiKey_RightCtrl)
                                value += "Ctrl+";
                            if (ImGui::GetIO().KeyShift && k != ImGuiKey_LeftShift && k != ImGuiKey_RightShift)
                                value += "Shift+";
                            if (ImGui::GetIO().KeyAlt && k != ImGuiKey_LeftAlt && k != ImGuiKey_RightAlt)
                                value += "Alt+";
                        }
                        assign(value + ImGui::GetKeyName(k));
                        break;
                    }
                }
            }
        }
        if (!_bindingError.empty())
            ImGui::TextWrapped("%s", _bindingError.c_str());
        for (const auto &action : actions) {
            const auto key = keyFor(action);
            ImGui::PushID(key.c_str());
            ImGui::Text("%s / %s", action.context.c_str(), action.label.c_str());
            if (reserved(action)) {
                ImGui::TextDisabled("Reserved by H-pattern; saved mappings retained but inactive.");
                if (_bindingCapture == key)
                    cancelCapture();
                ImGui::PopID();
                continue;
            }
            auto tokens = input::bindings(binding(action));
            for (const auto &other : actions) {
                if (reserved(other) || keyFor(other) == key || !input::actionsConflict(other, action))
                    continue;
                const auto others = input::bindings(binding(other));
                if (std::any_of(tokens.begin(), tokens.end(), [&](const auto &token) {
                        return std::any_of(others.begin(), others.end(), [&](const auto &candidate) {
                            return input::bindingsConflict(token, candidate, aliases);
                        });
                    }))
                    ImGui::TextDisabled("Overlaps with %s", other.label.c_str());
                else if (unknownEvents && std::any_of(tokens.begin(), tokens.end(), [&](const auto &token) {
                             return std::any_of(others.begin(), others.end(), [&](const auto &candidate) {
                                 return input::bindingsConflict(token, candidate, eventAliases);
                             });
                         }))
                    ImGui::TextDisabled("Possible overlap with %s (normalized joystick events)", other.label.c_str());
            }
            if (tokens.empty() && action.defaultBindings.empty() && !_pendingBindings.count(key))
                ImGui::TextDisabled("Native game controls");
            else if (tokens.empty())
                ImGui::TextDisabled("Unbound");
            for (size_t i = 0; i < tokens.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                ImGui::TextUnformatted(tokens[i].c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton("Remove")) {
                    const auto group = input::boundWith(action, tokens[i]);
                    std::erase_if(tokens, [&](const std::string &token) {
                        return std::find(group.begin(), group.end(), token) != group.end();
                    });
                    _pendingBindings[key] = input::encodeBindings(tokens);
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }
            // Beside the action too: the message at the top may be scrolled away.
            if (!_bindingError.empty() && _bindingErrorFor == key) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.55f, 0.35f, 1.0f));
                ImGui::TextWrapped("%s", _bindingError.c_str());
                ImGui::PopStyleColor();
            }
            if (ImGui::Button(_bindingCapture == key ? "Press input..."
                              : action.oneBinding    ? "Replace binding"
                                                     : "Add binding",
                              ImVec2(160, 0))) {
                disarm();
                _bindingCapture = key;
                _bindingPhysicalCapture = false;
                _bindingError.clear();
                _bindingErrorFor = key;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Capture axis / shifter")) {
                disarm();
                _bindingCapture = key;
                _bindingPhysicalCapture = true;
                _bindingDevice.clear();
                _bindingError.clear();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Choose input..."))
                ImGui::OpenPopup("input_choices");
            if (ImGui::BeginPopup("input_choices")) {
                auto option = [&](const std::string &token) {
                    if (ImGui::MenuItem(token.c_str())) {
                        cancelCapture();
                        _bindingCapture = key;
                        assign(token);
                    }
                };
                for (const auto *token : {"mouse:left", "mouse:right", "mouse:middle", "wheel:up", "wheel:down",
                                          "motion:x", "motion:y", "clutch:1", "clutch:2", "hat2:up", "hat2:down",
                                          "hat2:left", "hat2:right", "hat:up", "hat:down", "hat:left", "hat:right"})
                    option(token);
                for (const auto *prefix :
                     {"axis:", "axis2:", "joyaxis:", "joyaxis2:", "physicalaxis:", "physicalaxis2:", "pedalaxis:",
                      "pedalaxis2:", "shifteraxis:", "shifteraxis2:"}) {
                    if (ImGui::BeginMenu(prefix)) {
                        const int count = std::string(prefix).starts_with("axis") ? 6 : 32;
                        for (int axis = 0; axis < count; ++axis)
                            for (const auto *direction : {"", "+", "-"})
                                option(std::string(prefix) + std::to_string(axis) + direction);
                        ImGui::EndMenu();
                    }
                }
                if (ImGui::BeginMenu("Raw buttons / shifter")) {
                    for (int i = 0; i < 32; ++i) {
                        option("physical:" + std::to_string(i));
                        option("physical2:" + std::to_string(i));
                        option("joybutton:" + std::to_string(i));
                        option("joybutton2:" + std::to_string(i));
                        option("pedalbutton:" + std::to_string(i));
                        option("pedalbutton2:" + std::to_string(i));
                        option("shifterbutton:" + std::to_string(i));
                        option("shifterbutton2:" + std::to_string(i));
                    }
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("Player 2 buttons")) {
                    for (const auto *name :
                         {"GamepadFaceDown", "GamepadFaceRight", "GamepadFaceLeft", "GamepadFaceUp", "GamepadBack",
                          "GamepadStart", "GamepadL1", "GamepadR1", "GamepadL3", "GamepadR3", "GamepadDpadUp",
                          "GamepadDpadDown", "GamepadDpadLeft", "GamepadDpadRight"})
                        option(std::string("pad2:") + name);
                    ImGui::EndMenu();
                }
                ImGui::EndPopup();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Clear")) {
                _pendingBindings[key] = "";
                cancelCapture();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Default")) {
                _pendingBindings.erase(key);
                cancelCapture();
            }
            ImGui::PopID();
        }
        if (capabilities.nativeControls == NativeControls::kSynced) {
            ImGui::SeparatorText("Native controls (experimental)");
            const auto engine = _config.get(_bindingsTarget, "engine");
            const char *scope =
                engine == "unreal"
                    ? "Synchronize keyboard controls with the game's own Controls page on launch and return. The "
                      "mouse, joystick and keypad keep the game's bindings, and keys bound to anything else stay "
                      "taken."
                : engine == "stgenerations"
                    ? "Synchronize the away team and starship keys with the game's own Controls screen on launch "
                      "and return. Keypad keys keep the game's bindings; Mouse Look takes only the left or right "
                      "button."
                : engine == "nfs"
                    ? "Synchronize NFS III's 13 keyboard keys with its own Controls menu on launch and return. Each "
                      "takes one key; an arrow and its keypad digit are one key to the game. Digits, F keys and Shift, "
                      "which its menu refuses, can't be synced. The game's controller settings stay its own."
                : engine == "sith"
                    ? "Synchronize keyboard controls with the Controls page of the game's Setup on launch and return, for "
                      "the player the game last used. Keys the launcher can't name, the mouse and the joystick "
                      "keep the game's bindings, and keys bound to anything else stay taken."
                : engine == "age"
                    ? "Synchronize keyboard controls with the game's own Controls options on launch, when its "
                      "options are saved, and on return. Each control holds at most two keys; controller choice, "
                      "calibration and replay keys stay the game's."
                    : "Synchronize supported base-game controls on launch and return. Mods and opaque native "
                      "commands are excluded.";
            ImGui::TextWrapped("%s Save pending binding edits before choosing an authority.", scope);
            const bool enabled = _config.get(_bindingsTarget, "native_binding_sync") == "1";
            const auto request = _config.bindingAuthority(_bindingsTarget);
            if (!request.empty())
                ImGui::TextWrapped("Pending next launch: %s", request.c_str());
            const auto outcome = _config.bindingSyncOutcome(_bindingsTarget);
            if (!outcome.empty())
                ImGui::TextWrapped("Last session result: %s", outcome.c_str());
            if (enabled && request.empty()) {
                auto &reviews = _config.bindingConflictReviews;
                if (const auto it = reviews.find(_bindingsTarget); it != reviews.end()) {
                    auto &review = it->second;
                    std::vector<input::Action> enrolled;
                    for (const auto &action : actions)
                        if (review.baseline.count(input::bindingKey(action)))
                            enrolled.push_back(action);
                    const auto conflicts =
                        input::reconcileBindings(enrolled, review.baseline, review.launcher, review.native).conflicts;
                    ImGui::TextWrapped(
                        "Choose authority for each divergent action. Choices apply on the next base-game "
                        "session and are discarded if the reviewed values change.");
                    for (const auto &action : actions) {
                        const auto key = input::bindingKey(action);
                        if (!conflicts.count(key))
                            continue;
                        ImGui::PushID(key.c_str());
                        ImGui::TextUnformatted(action.label.c_str());
                        const auto l = input::encodeBindings(review.launcher.at(key));
                        const auto n = input::encodeBindings(review.native.at(key));
                        ImGui::TextWrapped("Launcher: %s | Native: %s", l.empty() ? "Unbound" : l.c_str(),
                                           n.empty() ? "Unbound" : n.c_str());
                        if (ImGui::Button("Keep launcher")) {
                            review.choices[key] = input::BindingSyncAuthority::kLauncher;
                            review.confirmed = false;
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Keep native")) {
                            review.choices[key] = input::BindingSyncAuthority::kNative;
                            review.confirmed = false;
                        }
                        if (const auto choice = review.choices.find(key); choice != review.choices.end())
                            ImGui::TextUnformatted(choice->second == input::BindingSyncAuthority::kLauncher
                                                       ? "Selected: launcher"
                                                       : "Selected: native");
                        ImGui::PopID();
                    }
                    if (ImGui::Button("Clear conflict choices")) {
                        review.choices.clear();
                        review.confirmed = false;
                    }
                    if (!conflicts.empty() && review.choices.size() == conflicts.size() &&
                        ImGui::Button("Confirm resolution for next launch"))
                        review.confirmed = true;
                    if (review.confirmed)
                        ImGui::TextUnformatted("Resolution queued for next base-game launch.");
                    ImGui::TextWrapped("Selections are temporary; save binding edits before selecting authority.");
                }
            }
            auto requestSync = [&](const std::string &authority) {
                const auto previous = _config;
                _config.set(_bindingsTarget, "native_binding_sync", "1");
                _config.unset(_bindingsTarget, "native_binding_sync_request");
                if (Error err = _config.save()) {
                    _config = previous;
                    _bindingError = err.message;
                } else {
                    _config.bindingConflictReviews.erase(_bindingsTarget);
                    _config.queueBindingAuthority(_bindingsTarget, authority);
                    _inputBindingsOpen = false;
                    cancelCapture();
                }
            };
            if (ImGui::Button("Import native controls..."))
                ImGui::OpenPopup("Confirm native controls");
            if (ImGui::BeginPopupModal("Confirm native controls", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextWrapped("On next launch, prefer supported native bindings over saved launcher bindings. "
                                   "Unsupported actions are preserved. Unsaved editor changes are discarded.");
                if (ImGui::Button("Confirm import")) {
                    requestSync("native");
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Export launcher controls..."))
                ImGui::OpenPopup("Confirm launcher controls");
            if (ImGui::BeginPopupModal("Confirm launcher controls", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextWrapped("On next launch, prefer explicitly saved target bindings for supported actions. "
                                   "Occupied or unsupported native keys cause rejection. Unsaved edits are discarded.");
                if (ImGui::Button("Confirm export")) {
                    requestSync("launcher");
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            if (enabled && ImGui::Button("Disable native synchronization")) {
                const auto previous = _config;
                _config.bindingConflictReviews.erase(_bindingsTarget);
                _config.takeBindingAuthority(_bindingsTarget);
                _config.unset(_bindingsTarget, "native_binding_sync");
                _config.unset(_bindingsTarget, "native_binding_sync_request");
                if (Error err = _config.save()) {
                    _config = previous;
                    _bindingError = err.message;
                }
            }
        }
        const auto ownControls = _config.get(_bindingsTarget, "engine");
        if ((ownControls == "unreal" || ownControls == "stgenerations" || ownControls == "nfs" ||
             ownControls == "sith") &&
            capabilities.nativeControls == NativeControls::kSynced &&
            _config.get(_bindingsTarget, "native_binding_sync") != "1") {
            ImGui::SeparatorText("The game's own controls");
            ImGui::TextWrapped(
                "%s The rest keep the keys the game's own settings give them.",
                ownControls == "unreal"
                    ? "Actions set here can't be changed on the game's Controls page, which lists them while it's open."
                    : "Actions set here take over from the game's own controls menu, which still shows its own keys "
                      "for them.");
        }
        if (ImGui::Button("Reset all defaults")) {
            _pendingBindings.clear();
            cancelCapture();
        }
        ImGui::SameLine();
        if (ImGui::Button("Save")) {
            const auto previous = _config;
            for (const auto &action : actions) {
                const auto key = keyFor(action);
                if (const auto it = _pendingBindings.find(key); it != _pendingBindings.end())
                    _config.set(_bindingsTarget, key, it->second);
                else
                    _config.unset(_bindingsTarget, key);
            }
            if (Error err = _config.save()) {
                _config = previous;
                _bindingError = err.message;
            } else {
                _inputBindingsOpen = false;
                cancelCapture();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            _inputBindingsOpen = false;
            cancelCapture();
        }
    } else {
        cancelCapture();
    }
    ImGui::End();
    if (!_inputBindingsOpen)
        cancelCapture();
}

} // namespace reluva
