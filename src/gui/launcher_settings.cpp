// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/launcher.h"
#include "gui/launcher_parts.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "common/developer.h"
#include "common/settings.h"
#include "engines/registry.h"
#include "gui/desktop_integration.h"
#include "gui/discord_presence.h"
#include "gui/library_layout.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <imgui.h>
#include <utility>

namespace reluva {

using namespace launcher_parts;

namespace {

// The settings every engine has (common/settings.h), as the launcher shows
// them. Each one's first choice is Reluva's default.
const std::vector<GameOption> &sharedSettings() {
    static const std::vector<GameOption> kList = [] {
        std::vector<GameOption> v;
        v.push_back({settings::kFullscreen,
                     "Start in",
                     "Alt+Enter switches between the two in a game.",
                     true,
                     {{"0", "A window"}, {"1", "Full screen"}}});
        v.push_back({settings::kFullscreenMode,
                     "Fullscreen mode",
                     "Borderless uses the desktop mode. Exclusive requests a supported display mode.",
                     true,
                     {{"borderless", "Borderless"}, {"exclusive", "Exclusive"}}});
        v.push_back({settings::kConfineMouse,
                     "Confine mouse while focused",
                     "Keep the visible pointer inside the focused game window; engines may release it for menus.",
                     false,
                     {}});
        v.push_back({settings::kRememberGameWindow,
                     "Remember game window",
                     "Restore the last windowed size and position for this installation.",
                     true,
                     {}});
        v.push_back({settings::kWindowScale,
                     "Window size",
                     "The window's size for a game, as a multiple of the game's own picture.",
                     true,
                     {{"", "As it is"},
                      {"auto", "2x where it fits, else 1x"},
                      {"1", "1x"},
                      {"2", "2x"},
                      {"3", "3x"},
                      {"4", "4x"}}});
        v.push_back({settings::kIntegerScaling,
                     "Scaling",
                     "Whole multiples keep every pixel sharp, with black borders.\n"
                     "They only show where the picture is scaled by an uneven amount (most full screens).",
                     true,
                     {{"0", "Any size, letterboxed"}, {"1", "Whole multiples only"}}});
        v.push_back({settings::kSmooth,
                     "Pixels",
                     "Smoothing only shows where the picture is scaled by an uneven amount.",
                     true,
                     {{"0", "Sharp"}, {"1", "Smoothed"}}});
        v.push_back({settings::kVsync,
                     "Vertical sync",
                     "Wait for the display's refresh: no tearing.",
                     true,
                     {{"1", "On"}, {"0", "Off"}}});
        v.push_back(
            {settings::kPauseOnFocusLoss,
             "Pause when window loses focus",
             "Suspend gameplay and its clock when switching to another window. Games may hide their picture or disallow pausing during multiplayer.",
             true,
             {{"1", "Yes"}, {"0", "No"}}});
        v.push_back({settings::kTitleLanguage,
                     "Window title: language",
                     "Include the detected game language.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
        v.push_back({settings::kTitleVersion,
                     "Window title: version",
                     "Include the detected game release or patch version.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
        v.push_back({settings::kTitleFps,
                     "Window title: FPS",
                     "Include the measured frame presentation rate in windowed mode.",
                     false,
                     {{"0", "No"}, {"1", "Yes"}}});
        GameOption volume{
            settings::kMasterVolume, "Master volume", "Every sound, as a share of how the game plays it.", true, {}};
        volume.choices.push_back({"100", "100%"});
        for (int p = 0; p <= 200; p += 10)
            if (p != 100)
                volume.choices.push_back({std::to_string(p), std::to_string(p) + "%"});
        v.push_back(volume);
        return v;
    }();
    return kList;
}

// A checkbox option as a list, for showing it beside its inherited value.
GameOption asChoices(const GameOption &o) {
    if (!o.choices.empty())
        return o;
    GameOption c = o;
    c.choices = o.defaultOn ? std::vector<std::pair<std::string, std::string>>{{"1", "On"}, {"0", "Off"}}
                            : std::vector<std::pair<std::string, std::string>>{{"0", "Off"}, {"1", "On"}};
    return c;
}

std::string shownValue(const GameOption &o, const std::string &value) {
    for (const auto &[v, text] : o.choices)
        if (v == value)
            return text;
    return value;
}

} // namespace

void Launcher::drawOptions() {
    if (_optionsFor != _gameSettingsTarget) {
        _optionsFor = _gameSettingsTarget;
        _options.clear();
        if (_config.hasSection(_gameSettingsTarget) && _gameSettingsTarget != Config::kGlobalSection)
            if (const MetaEngine *meta = findEngine(_config.get(_gameSettingsTarget, "engine")))
                _options =
                    meta->options(_config.get(_gameSettingsTarget, "gameid"), _config.get(_gameSettingsTarget, "path"));
    }
    const bool haveGame = _config.hasSection(_gameSettingsTarget) && _gameSettingsTarget != Config::kGlobalSection &&
                          !Config::isEngineSection(_gameSettingsTarget);
    if (!haveGame)
        return;
    if (!_options.empty())
        ImGui::SeparatorText("Game options");
    for (const GameOption &o : _options) {
        if (!o.choices.empty()) {
            // A list: the value kept, or the first (the default).
            const std::string value = _config.get(_gameSettingsTarget, o.key, o.choices.front().first);
            std::string shown = o.choices.front().second;
            for (const auto &[v, text] : o.choices)
                if (v == value)
                    shown = text;
            ImGui::TextUnformatted(o.label.c_str());
            if (!o.tooltip.empty() && ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", o.tooltip.c_str());
            ImGui::SetNextItemWidth(-1);
            if (ImGui::BeginCombo(("##" + o.key).c_str(), shown.c_str())) {
                for (const auto &[v, text] : o.choices)
                    if (ImGui::Selectable(text.c_str(), v == value)) {
                        saveSetting(_gameSettingsTarget, o.key, v);
                        _listOptions.erase(_gameSettingsTarget);
                    }
                ImGui::EndCombo();
            }
            continue;
        }
        bool on = _config.get(_gameSettingsTarget, o.key, o.defaultOn ? "1" : "0") != "0";
        if (ImGui::Checkbox(o.label.c_str(), &on)) {
            saveSetting(_gameSettingsTarget, o.key, on ? "1" : "0");
            _listOptions.erase(_gameSettingsTarget);
        }
        if (!o.tooltip.empty() && ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", o.tooltip.c_str());
    }
}

void Launcher::drawGameplaySettings(const std::string &section, const std::string &engineId,
                                    const GameplayCapabilities *capabilities) {
    ImGui::SeparatorText("Controller assignments");
    const auto profiles = decodeCollections(_config.get(Config::kGlobalSection, "controller_profiles"));
    for (int player = 0; player < 2; ++player) {
        GameOption profile{player == 0 ? settings::kControllerProfile : settings::kSecondControllerProfile,
                           "Player " + std::to_string(player + 1) + " profile",
                           "Reusable calibration; native defaults preserve existing controls.",
                           true,
                           {{"default", "Game defaults"}}};
        for (const auto &name : profiles)
            profile.choices.emplace_back(name, name);
        drawSetting(section, engineId, profile);
        GameOption device{player == 0 ? settings::kControllerDevice : settings::kSecondControllerDevice,
                          "Player " + std::to_string(player + 1) + " device",
                          "Explicit devices remain inactive when disconnected.",
                          true,
                          {{"auto", "Automatic"}, {"disabled", "Disabled"}}};
        const auto connected = SdlSystem::controllerDevices();
        device.choices.insert(device.choices.end(), connected.begin(), connected.end());
        const auto saved = _config.get(section, device.key);
        if (!saved.empty() && std::none_of(device.choices.begin(), device.choices.end(),
                                           [&](const auto &choice) { return choice.first == saved; }))
            device.choices.emplace_back(saved, saved + " (disconnected)");
        drawSetting(section, engineId, device);
        for (const bool pedals : {true, false}) {
            GameOption auxiliary{pedals ? settings::kPedalDevice[player] : settings::kShifterDevice[player],
                                 "Player " + std::to_string(player + 1) + (pedals ? " pedals" : " shifter"),
                                 "Explicit raw joystick assignment. Duplicate auxiliary assignments remain inactive.",
                                 true,
                                 {{"disabled", "Disabled"}}};
            for (const auto &choice : SdlSystem::controllerDevices(true))
                if (std::none_of(connected.begin(), connected.end(),
                                 [&](const auto &primary) { return primary.first == choice.first; }))
                    auxiliary.choices.push_back(choice);
            const auto selected = _config.get(section, auxiliary.key);
            if (!selected.empty() && std::none_of(auxiliary.choices.begin(), auxiliary.choices.end(),
                                                  [&](const auto &choice) { return choice.first == selected; }))
                auxiliary.choices.emplace_back(selected, selected + " (unavailable)");
            drawSetting(section, engineId, auxiliary);
        }
        ImGui::PushID(player);
        if (ImGui::TreeNode("Transmission setup")) {
            if (player != 0 || (engineId != "age" && engineId != "nfs"))
                ImGui::TextWrapped(
                    "Shared profile only: this player/engine does not yet consume transmission settings.");
            GameOption mode{settings::kTransmissionMode[player],
                            "Transmission mode",
                            "Shared transmission configuration; engine support is being integrated.",
                            true,
                            {{"native", "Game defaults"}, {"sequential", "Sequential"}, {"hpattern", "H-pattern"}}};
            drawSetting(section, engineId, mode);
            const auto transmission = settings::transmissionProfile(_config.settingsFor(section), player);
            if (engineId == "nfs" && player == 0) {
                ImGui::TextWrapped(
                    "The guest game must support and bind direct gear controls. Sequential/manual mode is selected in the game.");
                if (transmission.mode == settings::TransmissionMode::kHPattern)
                    ImGui::TextWrapped(
                        "H-pattern reserves virtual button 1 (reverse), 2–9 (gears 1–8), and 12 (clutch switch). Existing bindings are retained but inactive. Buttons 10–11 and POV remain available. No new guest clutch physics are provided.");
            }
            if (transmission.mode == settings::TransmissionMode::kHPattern) {
                GameOption clutch{settings::kClutchRequired[player],
                                  "Require clutch",
                                  "Require calibrated clutch travel for a gear change in supporting engines.",
                                  true,
                                  {{"0", "No"}, {"1", "Yes"}}};
                drawSetting(section, engineId, clutch);
                GameOption threshold{settings::kClutchThreshold[player],
                                     "Clutch threshold",
                                     "Minimum clutch depression for gear changes.",
                                     true,
                                     {{"0.25", "25%"}, {"0.5", "50%"}, {"0.75", "75%"}, {"1", "100%"}}};
                drawSetting(section, engineId, threshold);
                GameOption selectorMode{settings::shifterAxisModeKey(player),
                                        "Selector type",
                                        "Buttons or calibrated analogue positions.",
                                        true,
                                        {{"0", "Buttons"}, {"1", "Axes"}}};
                drawSetting(section, engineId, selectorMode);
                if (transmission.axisMode) {
                    for (int a = 0; a < 2; ++a) {
                        GameOption axis{settings::shifterAxisKey(player, a),
                                        a ? "Second selector axis" : "First selector axis",
                                        "Choose the physical shifter axis.",
                                        true,
                                        {{"-1", "Unassigned"}}};
                        for (int i = 0; i < 32; ++i)
                            axis.choices.emplace_back(std::to_string(i), "Axis " + std::to_string(i));
                        drawSetting(section, engineId, axis);
                    }
                    drawSetting(
                        section, engineId,
                        {settings::shifterToleranceKey(player),
                         "Position tolerance",
                         "Maximum distance from calibrated position on each axis.",
                         true,
                         {{"0.05", "0.05"}, {"0.1", "0.10"}, {"0.15", "0.15"}, {"0.2", "0.20"}, {"0.3", "0.30"}}});
                    const auto effective = _config.settingsFor(section);
                    const auto current = settings::transmissionProfile(effective, player);
                    const auto it = effective.find(settings::kShifterDevice[player]);
                    const auto shifter = it == effective.end() ? std::string{} : it->second;
                    int uses = 0;
                    for (int other = 0; other < 2; ++other)
                        for (const auto *role : {settings::kPedalDevice[other], settings::kShifterDevice[other]}) {
                            const auto found = effective.find(role);
                            if (found != effective.end() && found->second == shifter)
                                ++uses;
                        }
                    std::vector<float> axes;
                    uint32_t buttons = 0;
                    const int x = current.positionAxis[0];
                    const int y = current.positionAxis[1];
                    const bool ready = !shifter.empty() && shifter != "disabled" && shifter != "auto" && uses == 1 &&
                                       std::none_of(connected.begin(), connected.end(),
                                                    [&](const auto &d) { return d.first == shifter; }) &&
                                       SdlSystem::inspectController(shifter, axes, buttons) && x >= 0 &&
                                       x < int(axes.size()) && y < int(axes.size()) && x != y &&
                                       std::isfinite(axes[x]) && (y < 0 || std::isfinite(axes[y]));
                    const auto captureIdentity =
                        section + "\n" + settings::shifterCalibrationIdentity(effective, player);
                    const int frame = ImGui::GetFrameCount();
                    auto &capture = _shifterCapture[player];
                    if (!ready || _shifterCaptureIdentity[player] != captureIdentity ||
                        _shifterCaptureFrame[player] != frame - 1)
                        capture.reset();
                    _shifterCaptureIdentity[player] = captureIdentity;
                    _shifterCaptureFrame[player] = frame;
                    if (ready)
                        capture.sample(axes[x], y < 0 ? 0.0f : axes[y]);
                    float captureX = 0;
                    float captureY = 0;
                    const bool stable = ready && capture.average(current.tolerance * .5f, captureX, captureY);
                    ImGui::TextWrapped(
                        "Hold each gear or neutral steady for eight samples before capturing. Recalibrate all positions after changing axes.");
                    if (ready && !stable)
                        ImGui::TextDisabled("Waiting for stable position...");
                    for (int selector = 0; selector < 10; ++selector) {
                        ImGui::PushID(selector);
                        const auto key = settings::shifterPositionKey(player, selector);
                        const auto label = selector == 9   ? std::string("Neutral")
                                           : selector == 0 ? std::string("Reverse")
                                                           : "Gear " + std::to_string(selector);
                        ImGui::Text("%s: %s", label.c_str(),
                                    current.positionSet[selector] ? "Calibrated" : "Unassigned");
                        ImGui::SameLine();
                        ImGui::BeginDisabled(!stable);
                        if (ImGui::SmallButton("Capture position")) {
                            const auto before = _config;
                            _config.set(section, key, std::to_string(captureX) + "," + std::to_string(captureY));
                            _config.set(section, settings::shifterCalibrationKey(player, selector),
                                        settings::shifterCalibrationIdentity(effective, player));
                            if (Error err = _config.save()) {
                                _config = before;
                                _status = err.message;
                            }
                        }
                        ImGui::EndDisabled();
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Clear position")) {
                            const auto before = _config;
                            _config.set(section, key, "");
                            _config.set(section, settings::shifterCalibrationKey(player, selector), "");
                            if (Error err = _config.save()) {
                                _config = before;
                                _status = err.message;
                            }
                        }
                        ImGui::PopID();
                    }
                    if (!current.valid)
                        ImGui::TextWrapped(
                            "Incomplete, stale or overlapping positions: recapture or clear invalid positions.");
                } else
                    for (int selector = 0; selector < 9; ++selector) {
                        const auto key = settings::gearButtonKey(player, selector);
                        GameOption gear{
                            key,
                            selector ? "Gear " + std::to_string(selector) : "Reverse gear",
                            "Physical button on the assigned standalone shifter; duplicate buttons are invalid.",
                            true,
                            {{"-1", "Unassigned"}}};
                        for (int button = 0; button < 32; ++button)
                            gear.choices.emplace_back(std::to_string(button), "Button " + std::to_string(button));
                        drawSetting(section, engineId, gear);
                        ImGui::PushID(selector);
                        const auto effective = _config.settingsFor(section);
                        const auto assigned = effective.find(settings::kShifterDevice[player]);
                        const std::string shifter = assigned == effective.end() ? "" : assigned->second;
                        int uses = 0;
                        for (int other = 0; other < 2; ++other)
                            for (const auto *role : {settings::kPedalDevice[other], settings::kShifterDevice[other]}) {
                                const auto it = effective.find(role);
                                if (it != effective.end() && it->second == shifter)
                                    ++uses;
                            }
                        const bool eligible = !shifter.empty() && shifter != "disabled" && shifter != "auto" &&
                                              uses == 1 &&
                                              std::none_of(connected.begin(), connected.end(),
                                                           [&](const auto &d) { return d.first == shifter; });
                        ImGui::BeginDisabled(!eligible);
                        if (ImGui::SmallButton("Capture gear button...")) {
                            _gearCaptureSection = section;
                            _gearCaptureDevice = shifter;
                            _gearCaptureSelector = selector;
                            _gearCaptureArmed = false;
                            _gearCaptureMessage.clear();
                            ImGui::OpenPopup("Capture gear");
                        }
                        ImGui::EndDisabled();
                        if (ImGui::BeginPopupModal("Capture gear", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                            ImGui::TextWrapped("Return the assigned shifter to neutral, then engage the desired gear.");
                            std::vector<float> axes;
                            uint32_t buttons = 0;
                            const bool ready = eligible && _gearCaptureSection == section &&
                                               _gearCaptureDevice == shifter && _gearCaptureSelector == selector &&
                                               SdlSystem::inspectController(shifter, axes, buttons);
                            const int captured = settings::captureGearButton(ready, buttons, _gearCaptureArmed);
                            if (!ready)
                                ImGui::TextDisabled("Assigned shifter unavailable or changed.");
                            else if (!_gearCaptureArmed)
                                ImGui::TextDisabled("Waiting for neutral.");
                            else
                                ImGui::TextDisabled("Ready; engage a single gear.");
                            if (captured >= 0) {
                                bool duplicate = false;
                                for (int other = 0; other < 9; ++other)
                                    if (other != selector && transmission.gearButton[other] == captured)
                                        duplicate = true;
                                if (duplicate)
                                    _gearCaptureMessage = "Button is assigned to another gear. Release and retry.";
                                else {
                                    const auto before = _config;
                                    _config.set(section, key, std::to_string(captured));
                                    if (Error err = _config.save()) {
                                        _config = before;
                                        _gearCaptureMessage = err.message;
                                    } else
                                        ImGui::CloseCurrentPopup();
                                }
                            }
                            if (!_gearCaptureMessage.empty())
                                ImGui::TextWrapped("%s", _gearCaptureMessage.c_str());
                            if (ImGui::Button("Cancel"))
                                ImGui::CloseCurrentPopup();
                            ImGui::EndPopup();
                        }
                        ImGui::PopID();
                    }
                if (!transmission.axisMode) {
                    if (!transmission.valid)
                        ImGui::TextWrapped("Duplicate gear buttons: selection disabled until corrected.");
                    ImGui::TextDisabled("Release all assigned gear selectors for neutral.");
                }
            }
            ImGui::TreePop();
        }
        if (ImGui::SmallButton("Identify controller...")) {
            _identifySection = section;
            _identifyKey = device.key;
            _identifyArmed = false;
            ImGui::OpenPopup("Identify controller");
        }
        if (ImGui::BeginPopupModal("Identify controller", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("Release all controller buttons, then press a button on the desired controller.");
            const auto detected = SdlSystem::identifyController();
            if (detected.empty())
                _identifyArmed = true;
            if (_identifyArmed && !detected.empty()) {
                const auto before = _config;
                _config.set(_identifySection, _identifyKey, detected);
                if (Error err = _config.save()) {
                    _config = before;
                    _status = err.message;
                }
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (ImGui::Button("Manage controller profiles..."))
        _controllerProfilesOpen = true;
    if (ImGui::Button("Monitor assigned controllers...")) {
        _assignedMonitorTarget = section;
        for (auto &filter : _assignedFilter)
            filter.reset();
        _assignedPreview[0] = {};
        _assignedPreview[1] = {};
        _assignedMonitorOpen = true;
    }
    if (capabilities && capabilities->actionBindings && ImGui::Button("Configure game actions...")) {
        _bindingsTarget = section;
        _pendingBindings.clear();
        _bindingCapture.clear();
        _bindingError.clear();
        if (const auto *meta = findEngine(engineId))
            for (const auto &action : meta->inputActions(_config.get(section, "gameid"))) {
                const auto key = "binding." + action.context + "." + action.id;
                if (_config.has(section, key))
                    _pendingBindings[key] = _config.get(section, key);
            }
        _inputBindingsOpen = true;
    }
    ImGui::SeparatorText("Gameplay and audio output");
    drawSetting(section, engineId,
                {settings::kScreenshotKey,
                 "Screenshot shortcut",
                 "Capture the displayed game frame as a PNG. The chosen shortcut is reserved by Reluva.",
                 true,
                 {{"F12", "F12"}, {"F11", "F11"}, {"PrintScreen", "Print Screen"}, {"off", "Disabled"}}});
    GameOption output{settings::kAudioDevice,
                      "Playback device",
                      "Applied at game startup. Missing or unavailable devices fall back to the system default.",
                      true,
                      {{"", "System default"}}};
    int count = 0;
    if (auto *devices = SDL_GetAudioPlaybackDevices(&count)) {
        for (int i = 0; i < count; ++i) {
            const char *name = SDL_GetAudioDeviceName(devices[i]);
            if (name && *name && std::none_of(output.choices.begin(), output.choices.end(), [&](const auto &choice) {
                    return choice.first == name;
                }))
                output.choices.emplace_back(name, name);
        }
        SDL_free(devices);
    }
    const auto configured = _config.get(section, settings::kAudioDevice);
    if (!configured.empty() && std::none_of(output.choices.begin(), output.choices.end(),
                                            [&](const auto &choice) { return choice.first == configured; }))
        output.choices.emplace_back(configured, configured + " (unavailable)");
    drawSetting(section, engineId, output);
    if (!capabilities) {
        ImGui::TextWrapped(
            "Manual pause and custom frame rate limits are available in Game Settings only for verified games.");
        return;
    }
    if (capabilities->manualPause)
        drawSetting(section, engineId,
                    {settings::kManualPause,
                     "Manual pause (Pause/Break)",
                     "Suspend gameplay only when the engine permits it.",
                     false,
                     {}});
    if (capabilities->maximumSafeFps >= 15) {
        GameOption fps{settings::kFpsLimit,
                       "Maximum FPS",
                       "Presentation cap within the supported range; VSync and native pacing may run slower.",
                       true,
                       {{"0", "Engine default"}}};
        for (int rate : {15, 30, 45, 50, 60, 75, 85, 90, 100, 120, 144, 165, 240, 360})
            if (rate >= capabilities->minimumSafeFps && rate <= capabilities->maximumSafeFps)
                fps.choices.emplace_back(std::to_string(rate), std::to_string(rate) + " FPS");
        drawSetting(section, engineId, fps);
    } else if (!capabilities->fpsRestriction.empty()) {
        ImGui::TextWrapped("%s", capabilities->fpsRestriction.c_str());
    }
}

void Launcher::drawGameSettingsWindow() {
    if (!_gameSettingsOpen)
        return;
    if (!_config.hasSection(_gameSettingsTarget) || _gameSettingsTarget == Config::kGlobalSection ||
        Config::isEngineSection(_gameSettingsTarget)) {
        _gameSettingsOpen = false;
        return;
    }
    const float scale = ImGui::GetStyle().FontScaleDpi;
    const auto work = ImGui::GetMainViewport()->WorkSize;
    ImGui::SetNextWindowSize(
        ImVec2(layout::dialogExtent(460 * scale, work.x), layout::dialogExtent(560 * scale, work.y)),
        ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Game Settings", &_gameSettingsOpen)) {
        ImGui::TextWrapped("%s", _config.get(_gameSettingsTarget, "description", _gameSettingsTarget).c_str());
        drawOptions();
        const std::string engineId = _config.get(_gameSettingsTarget, "engine");
        if (const MetaEngine *meta = findEngine(engineId)) {
            const auto own = meta->engineOptions();
            if (!own.empty()) {
                ImGui::SeparatorText(meta->name());
                for (const GameOption &o : own)
                    drawSetting(_gameSettingsTarget, engineId, o);
            }
        }
        ImGui::SeparatorText("Display and sound");
        for (const GameOption &o : sharedSettings())
            drawSetting(_gameSettingsTarget, engineId, o);
        const auto *meta = findEngine(engineId);
        const auto capabilities =
            meta ? meta->gameplayCapabilities(_config.get(_gameSettingsTarget, "gameid")) : GameplayCapabilities{};
        drawGameplaySettings(_gameSettingsTarget, engineId, &capabilities);
    }
    ImGui::End();
}

std::string Launcher::inheritedValue(const std::string &section, const std::string &engineId, const GameOption &option,
                                     std::string *from) const {
    const GameOption o = asChoices(option);
    const std::string engineSection = engineId.empty() ? std::string() : Config::engineSection(engineId);
    if (section != engineSection && !engineSection.empty() && _config.has(engineSection, o.key)) {
        if (from)
            *from = "engine's";
        return _config.get(engineSection, o.key);
    }
    if (section != Config::kGlobalSection && _config.has(Config::kGlobalSection, o.key)) {
        if (from)
            *from = "every game's";
        return _config.get(Config::kGlobalSection, o.key);
    }
    if (from)
        *from = "default";
    return o.choices.front().first;
}

void Launcher::drawSetting(const std::string &section, const std::string &engineId, const GameOption &option) {
    const GameOption o = asChoices(option);
    const bool set = _config.has(section, o.key);
    std::string from;
    const std::string inherited = inheritedValue(section, engineId, o, &from);
    // Unset, it's what the level above has: shown with where that is.
    const std::string inheritedText = shownValue(o, inherited) + " (" + from + ")";
    const std::string shown = set ? shownValue(o, _config.get(section, o.key)) : inheritedText;
    ImGui::TextUnformatted(o.label.c_str());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s%s", o.tooltip.empty() ? "" : (o.tooltip + "\n\n").c_str(),
                          set ? "Set here; the first choice in the list takes the level above's again."
                              : "Not set here: as the level above has it (engine's: all this engine's games; "
                                "every game's: Settings..., Every game).");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(("##" + section + o.key).c_str(), shown.c_str())) {
        if (ImGui::Selectable(inheritedText.c_str(), !set)) {
            saveSetting(section, o.key, std::nullopt);
        }
        for (const auto &[v, text] : o.choices)
            if (ImGui::Selectable((text + "##" + v).c_str(), set && _config.get(section, o.key) == v)) {
                saveSetting(section, o.key, v);
            }
        ImGui::EndCombo();
    }
}

void Launcher::drawSettingsWindow() {
    if (!_settingsOpen)
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(460 * scale, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(560 * scale, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Settings", &_settingsOpen)) {
        ImGui::End();
        return;
    }
    // Whose settings: every game's, or one engine's games' (those it has).
    const MetaEngine *engine = _settingsEngine.empty() ? nullptr : findEngine(_settingsEngine);
    const std::string current = engine ? std::string("All ") + engine->name() + " games" : "Every game";
    ImGui::TextUnformatted("Settings for");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##settingsfor", current.c_str())) {
        if (ImGui::Selectable("Every game", !engine))
            _settingsEngine.clear();
        for (const MetaEngine *e : allEngines()) {
            if (std::string(e->id()) == "testbed")
                continue;
            if (ImGui::Selectable((std::string("All ") + e->name() + " games").c_str(), engine == e))
                _settingsEngine = e->id();
        }
        ImGui::EndCombo();
    }
    ImGui::SeparatorText("Library preferences");
    if (ImGui::Checkbox("Remember active filters", &_rememberFilters))
        saveLibraryFilters();
    if (ImGui::Button("Customize library columns..."))
        _columnsOpen = true;
    if (ImGui::Button("Manage collections..."))
        _collectionsOpen = true;
    if (ImGui::Button("Manage library folders..."))
        _libraryFoldersOpen = true;
    ImGui::SeparatorText("Launcher preferences");
    drawAppearanceSettings();
    drawDesktopSettings();
    ImGui::SeparatorText("Library transfer");
    ImGui::BeginDisabled(_pickState->pending || _importRunning || _maintenanceRunning || _moveRunning ||
                         _portableMigrationRunning || _importPlan.has_value());
    if (ImGui::Button("Export Library..."))
        pickMaintenance(Pick::kExportLibrary);
    if (ImGui::GetContentRegionAvail().x > 150 * scale)
        ImGui::SameLine();
    if (ImGui::Button("Import Library..."))
        pickMaintenance(Pick::kImportLibrary);
    ImGui::EndDisabled();
    ImGui::TextWrapped(
        "For individual games, select a game and open Game Settings. Use Tab or controller navigation to move between controls; activate Start to launch.");
    ImGui::Separator();
    const std::string section = engine ? Config::engineSection(engine->id()) : Config::kGlobalSection;
    if (engine) {
        const auto own = engine->engineOptions();
        if (!own.empty()) {
            ImGui::SeparatorText(engine->name());
            for (const GameOption &o : own)
                drawSetting(section, engine->id(), o);
        }
    }
    ImGui::SeparatorText("Display and sound");
    for (const GameOption &o : sharedSettings())
        drawSetting(section, engine ? engine->id() : "", o);
    drawGameplaySettings(section, engine ? engine->id() : "", nullptr);
    ImGui::End();
}

void Launcher::startUpdateCheck(bool manual) {
    if (_updateRunning)
        return;
    _updateRunning = true;
    _updateSuccess = false;
    _updateManual = manual;
    _updateCancel = false;
    _updateDone = false;
    try {
        _updateThread = std::thread([this] {
            try {
                _updateResult = desktop::checkUpdates(_updateAvailable, _updateSuccess, &_updateCancel);
            } catch (const std::exception &e) {
                _updateAvailable = false;
                _updateSuccess = false;
                _updateResult = e.what();
            } catch (...) {
                _updateAvailable = false;
                _updateSuccess = false;
                _updateResult = "Update check failed unexpectedly.";
            }
            _updateDone = true;
        });
    } catch (const std::exception &e) {
        _updateResult = e.what();
        _updateAvailable = false;
        _updateDone = true;
        finishUpdateCheck();
    }
}

void Launcher::finishUpdateCheck() {
    if (!_updateDone)
        return;
    if (_updateThread.joinable())
        _updateThread.join();
    _updateDone = false;
    _updateRunning = false;
    _updateMessage = _updateResult;
    _updateNotice = _updateManual || _updateAvailable;
    const auto now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    desktop::recordUpdateCheck(_config, now, _updateMessage, _updateSuccess);
    if (Error err = _config.save())
        _status = "Could not save update history: " + err.message;
}

bool Launcher::saveSetting(const std::string &section, const std::string &key,
                           const std::optional<std::string> &value) {
    const bool had = _config.has(section, key);
    const auto old = _config.get(section, key);
    if (value)
        _config.set(section, key, *value);
    else
        _config.unset(section, key);
    if (Error err = _config.save()) {
        if (had)
            _config.set(section, key, old);
        else
            _config.unset(section, key);
        _status = "Not saved: " + err.message;
        return false;
    }
    return true;
}

void Launcher::drawSystemInformation() {
    if (!_systemInfoOpen)
        return;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowSize(ImVec2(layout::dialogExtent(620 * scale, ImGui::GetMainViewport()->WorkSize.x),
                                    layout::dialogExtent(520 * scale, ImGui::GetMainViewport()->WorkSize.y)),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("System Information", &_systemInfoOpen)) {
        if (ImGui::Button("Copy"))
            SDL_SetClipboardText(sysinfo::text(_systemInfo).c_str());
        ImGui::SameLine();
        // Controllers and displays come and go while the launcher is open.
        if (ImGui::Button("Refresh"))
            _systemInfo = sysinfo::gather(_sys.renderer(), _libraryDir.parent_path());
        ImGui::SameLine();
        if (ImGui::Button("Save Diagnostic Report"))
            saveDiagnosticReport({});
        if (ImGui::BeginChild("system_info", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
            for (const auto &section : _systemInfo) {
                ImGui::SeparatorText(section.title.c_str());
                if (ImGui::BeginTable(section.title.c_str(), 2, ImGuiTableFlags_SizingStretchProp)) {
                    ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 150 * scale);
                    ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
                    for (const auto &[label, value] : section.fields) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextDisabled("%s", label.c_str());
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextWrapped("%s", value.c_str());
                    }
                    ImGui::EndTable();
                }
            }
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

void Launcher::applyAppearance() {
    auto &style = ImGui::GetStyle();
    style = ImGuiStyle{};
    _systemTheme = SDL_GetSystemTheme();
    const bool light = _theme == "light" || (_theme == "system" && _systemTheme == SDL_SYSTEM_THEME_LIGHT);
    if (light)
        ImGui::StyleColorsLight(&style);
    else
        ImGui::StyleColorsDark(&style);
    if (_theme == "custom") {
        auto color = [](const float *rgb, float alpha = 1.0f) { return ImVec4(rgb[0], rgb[1], rgb[2], alpha); };
        auto &c = style.Colors;
        c[ImGuiCol_WindowBg] = color(_customBackground);
        c[ImGuiCol_ChildBg] = c[ImGuiCol_PopupBg] = color(_customPanel);
        c[ImGuiCol_Text] = color(_customText);
        c[ImGuiCol_TextDisabled] = color(_customText, 0.5f);
        c[ImGuiCol_Button] = color(_customButton);
        c[ImGuiCol_ButtonHovered] = color(_customAccent, 0.85f);
        c[ImGuiCol_ButtonActive] = color(_customAccent);
        c[ImGuiCol_Header] = color(_customSelection);
        c[ImGuiCol_HeaderHovered] = color(_customSelection, 0.8f);
        c[ImGuiCol_HeaderActive] = color(_customAccent);
        c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = color(_customAccent);
        c[ImGuiCol_FrameBg] = color(_customPanel);
        c[ImGuiCol_FrameBgHovered] = color(_customSelection, 0.7f);
        c[ImGuiCol_FrameBgActive] = color(_customSelection);
        c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = color(_customPanel);
        c[ImGuiCol_SeparatorHovered] = c[ImGuiCol_SeparatorActive] = color(_customAccent);
    }
    style.WindowRounding = 6;
    style.ChildRounding = 4;
    style.FrameRounding = 4;
    style.PopupRounding = 5;
    style.GrabRounding = 3;
    style.ScrollbarRounding = 5;
    style.ItemSpacing = ImVec2(8, 6);
    style.FramePadding = ImVec2(8, 5);
    const float scale = _dpiScale * _interfaceScale;
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
}

void Launcher::drawAppearanceSettings() {
    if (!ImGui::CollapsingHeader("Appearance"))
        return;
    bool changed = false;
    if (ImGui::BeginCombo("Theme", _theme.c_str())) {
        for (const auto &[label, value] :
             {std::pair{"Dark", "dark"}, {"Light", "light"}, {"System", "system"}, {"Custom", "custom"}})
            if (ImGui::Selectable(label, _theme == value)) {
                _theme = value;
                changed = true;
            }
        ImGui::EndCombo();
    }
    const std::pair<const char *, float *> palette[] = {
        {"accent", _customAccent}, {"background", _customBackground}, {"text", _customText},
        {"panel", _customPanel},   {"selection", _customSelection},   {"button", _customButton}};
    if (_theme == "custom") {
        for (const auto &[key, rgb] : palette)
            changed |= ImGui::ColorEdit3(key, rgb);
        const float ratio =
            std::min({layout::contrast(_customText, _customBackground), layout::contrast(_customText, _customPanel),
                      layout::contrast(_customText, _customButton), layout::contrast(_customText, _customSelection)});
        ImGui::Text("Minimum text contrast: %.2f:1", ratio);
        if (ratio < 4.5f)
            ImGui::TextWrapped("Some custom colours may be difficult to read. Aim for at least 4.5:1 contrast.");
        if (ImGui::Button("Reset custom colours")) {
            const float defaults[][3] = {{.26f, .52f, .85f}, {.08f, .09f, .11f}, {.94f, .94f, .94f},
                                         {.12f, .13f, .16f}, {.19f, .36f, .62f}, {.20f, .30f, .45f}};
            for (size_t i = 0; i < 6; ++i)
                std::copy_n(defaults[i], 3, palette[i].second);
            changed = true;
        }
    }
    int percent = static_cast<int>(_interfaceScale * 100 + 0.5f);
    if (ImGui::SliderInt("Interface scale", &percent, 75, 200, "%d%%")) {
        _interfaceScale = percent / 100.0f;
        changed = true;
    }
    ImGui::TextWrapped("Interface scale is relative to display DPI and does not change game resolution.");
    if (ImGui::Button("Reset interface scale")) {
        _interfaceScale = 1.0f;
        changed = true;
    }
    if (ImGui::Button("Reset sidebar width")) {
        _sidebarWidth = 240.0f;
        changed = true;
    }
    if (changed) {
        _appearanceDirty = true;
        const auto section = Config::kGlobalSection;
        _config.set(section, "launcher_theme", _theme);
        _config.set(section, "interface_scale", std::to_string(_interfaceScale));
        _config.set(section, "sidebar_width", std::to_string(_sidebarWidth));
        for (const auto &[key, rgb] : palette)
            for (int i = 0; i < 3; ++i)
                _config.set(section, std::string("theme_") + key + "_" + std::to_string(i), std::to_string(rgb[i]));
        if (Error err = _config.save())
            _status = err.message;
    }
    if (ImGui::Checkbox("Minimise launcher to system tray", &_minimizeToTray)) {
        _config.set(Config::kGlobalSection, "minimize_to_tray", _minimizeToTray ? "1" : "0");
        if (Error err = _config.save())
            _status = err.message;
    }
}

void Launcher::rememberLauncherWindow() {
    const auto flags = SDL_GetWindowFlags(_sys.window());
    if (_trayHidden || (flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIDDEN)))
        return;
    _windowMaximized = (flags & SDL_WINDOW_MAXIMIZED) != 0;
    if (_windowMaximized)
        return;
    int w = 0;
    int h = 0;
    int x = 0;
    int y = 0;
    if (SDL_GetWindowSize(_sys.window(), &w, &h) && w > 0 && h > 0) {
        _windowW = w;
        _windowH = h;
    }
    if (SDL_GetWindowPosition(_sys.window(), &x, &y)) {
        _windowX = x;
        _windowY = y;
        _windowPositionValid = true;
    }
}

void Launcher::restoreLauncherWindow() {
    SDL_RestoreWindow(_sys.window());
    SDL_Rect bounds{};
    SDL_DisplayID display = SDL_GetPrimaryDisplay();
    if (_windowPositionValid) {
        SDL_Point point{_windowX + std::max(0, _windowW / 2), _windowY + std::max(0, _windowH / 2)};
        const auto candidate = SDL_GetDisplayForPoint(&point);
        if (candidate)
            display = candidate;
    }
    if (_windowW > 0 && _windowH > 0 && SDL_GetDisplayUsableBounds(display, &bounds)) {
        const int w = std::min(std::max(320, _windowW), bounds.w);
        const int h = std::min(std::max(240, _windowH), bounds.h);
        SDL_SetWindowSize(_sys.window(), w, h);
        if (_windowPositionValid)
            SDL_SetWindowPosition(_sys.window(), std::clamp(_windowX, bounds.x, bounds.x + bounds.w - w),
                                  std::clamp(_windowY, bounds.y, bounds.y + bounds.h - h));
    }
    if (_windowMaximized)
        SDL_MaximizeWindow(_sys.window());
    SDL_SyncWindow(_sys.window());
}

void Launcher::saveLauncherSession() {
    const auto section = Config::kGlobalSection;
    _config.set(section, "last_selected", _lastSelected);
    _config.set(section, "launcher_w", std::to_string(_windowW));
    _config.set(section, "launcher_h", std::to_string(_windowH));
    _config.set(section, "launcher_x", std::to_string(_windowX));
    _config.set(section, "launcher_y", std::to_string(_windowY));
    _config.set(section, "launcher_position_valid", _windowPositionValid ? "1" : "0");
    _config.set(section, "launcher_maximized", _windowMaximized ? "1" : "0");
    _config.set(section, "sidebar_width", std::to_string(_sidebarWidth));
    if (Error err = _config.save())
        _status = err.message;
}

bool Launcher::hideToTray() {
    if (_trayHidden)
        return true;
    // Do not hide the only way to cancel an ongoing file operation.
    if (_pickState->pending || _importRunning || _maintenanceRunning || _moveRunning || _portableMigrationRunning ||
        _portableRestartRequired || _importPlan)
        return false;
    SDL_Surface *icon = SDL_CreateSurface(24, 24, SDL_PIXELFORMAT_RGBA32);
    if (icon) {
        SDL_FillSurfaceRect(icon, nullptr, SDL_MapSurfaceRGBA(icon, 35, 79, 140, 255));
        SDL_Rect stem{6, 5, 3, 14};
        SDL_Rect arm{9, 5, 8, 3};
        SDL_Rect leg{9, 11, 8, 3};
        const auto white = SDL_MapSurfaceRGBA(icon, 255, 255, 255, 255);
        SDL_FillSurfaceRect(icon, &stem, white);
        SDL_FillSurfaceRect(icon, &arm, white);
        SDL_FillSurfaceRect(icon, &leg, white);
    }
    _tray = SDL_CreateTray(icon, "Reluva");
    if (icon)
        SDL_DestroySurface(icon);
    if (!_tray) {
        _status = "System tray unavailable; using normal minimisation.";
        return false;
    }
    auto *menu = SDL_CreateTrayMenu(_tray);
    auto *restore = menu ? SDL_InsertTrayEntryAt(menu, -1, "Restore Reluva", SDL_TRAYENTRY_BUTTON) : nullptr;
    auto *quit = menu ? SDL_InsertTrayEntryAt(menu, -1, "Quit", SDL_TRAYENTRY_BUTTON) : nullptr;
    if (!restore || !quit) {
        destroyTray();
        _status = "System tray menu unavailable; using normal minimisation.";
        return false;
    }
    SDL_SetTrayEntryCallback(
        restore, [](void *data, SDL_TrayEntry *) { static_cast<Launcher *>(data)->_trayRestore = true; }, this);
    SDL_SetTrayEntryCallback(
        quit, [](void *data, SDL_TrayEntry *) { static_cast<Launcher *>(data)->_trayQuit = true; }, this);
    if (!SDL_HideWindow(_sys.window())) {
        destroyTray();
        return false;
    }
    _trayHidden = true;
    saveLauncherSession();
    return true;
}

void Launcher::destroyTray() {
    if (_tray) {
        SDL_DestroyTray(_tray);
        _tray = nullptr;
    }
    _trayHidden = false;
}

void Launcher::drawDesktopSettings() {
    if (!ImGui::CollapsingHeader("Desktop and updates"))
        return;
    bool portable = desktop::portableMode();
    ImGui::BeginDisabled(_portableMigrationRunning || _portableRestartRequired || _pickState->pending ||
                         _importRunning || _maintenanceRunning || _moveRunning || _importPlan.has_value());
    if (ImGui::Checkbox("Portable mode (restart required)", &portable)) {
        if (portable && !_portableAtStartup)
            _portableChoiceOpen = true;
        else {
            const auto err = desktop::setPortableMode(portable);
            _status = err ? err.message : "Restart Reluva to switch data directories. Existing data was not moved.";
            if (!err)
                _portableRestartRequired = true;
        }
    }
    ImGui::EndDisabled();
    if (portable != _portableAtStartup)
        ImGui::TextWrapped("Restart required. Current session continues using its original data directory.");
    if (kDeveloperKeys) {
        bool developer = developerMode();
        if (ImGui::Checkbox("Developer mode", &developer)) {
            if (saveSetting(Config::kGlobalSection, "developer_mode", developer ? "1" : "0"))
                setDeveloperMode(developer);
            // Engines list their Developer: settings only in developer mode.
            _listOptions.clear();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("The games' debug keys and each game's Developer: settings. In builds for developers "
                              "only.");
    }
    ImGui::Text("Version: %s", desktop::version());
    ImGui::SameLine();
    if (ImGui::SmallButton("System Information...")) {
        _systemInfo = sysinfo::gather(_sys.renderer(), _libraryDir.parent_path());
        _systemInfoOpen = true;
    }
    bool updates = _config.get(Config::kGlobalSection, "check_updates", "1") == "1";
    ImGui::BeginDisabled(!desktop::updateCheckAvailable());
    if (ImGui::Checkbox("Automatically check for updates", &updates)) {
        saveSetting(Config::kGlobalSection, "check_updates", updates ? "1" : "0");
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(_updateRunning || !desktop::updateCheckAvailable());
    if (ImGui::Button("Check for updates"))
        startUpdateCheck(true);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("View releases"))
        SDL_OpenURL("https://github.com/Eldricos/Reluva3D/releases");
    if (_updateRunning)
        ImGui::TextDisabled("Checking...");
    else if (!desktop::updateCheckAvailable())
        ImGui::TextWrapped("%s", desktop::updateCheckMissing());
    else {
        const auto last =
            _updateMessage.empty() ? _config.get(Config::kGlobalSection, "update_check_result") : _updateMessage;
        if (!last.empty())
            ImGui::TextWrapped("Last check: %s", last.c_str());
        ImGui::TextDisabled("Automatic checks: daily; retry after one hour on failure.");
    }
    bool presence = _config.get(Config::kGlobalSection, "discord_presence", "0") == "1" && discord::available();
    ImGui::BeginDisabled(!discord::available());
    if (ImGui::Checkbox("Discord Rich Presence", &presence)) {
        saveSetting(Config::kGlobalSection, "discord_presence", presence ? "1" : "0");
    }
    ImGui::EndDisabled();
    if (!discord::available())
        ImGui::TextWrapped("%s", discord::missing());
    else {
        ImGui::TextWrapped("Shares the game title with the local Discord client while playing.");
        if (presence)
            ImGui::TextWrapped("%s", discord::statusText());
        ImGui::BeginDisabled(!presence);
        bool showTitle = _config.get(Config::kGlobalSection, "discord_title", "1") == "1";
        if (ImGui::Checkbox("Show game title", &showTitle)) {
            saveSetting(Config::kGlobalSection, "discord_title", showTitle ? "1" : "0");
        }
        bool elapsed = _config.get(Config::kGlobalSection, "discord_elapsed", "1") == "1";
        if (ImGui::Checkbox("Show elapsed play time", &elapsed)) {
            saveSetting(Config::kGlobalSection, "discord_elapsed", elapsed ? "1" : "0");
        }
        ImGui::EndDisabled();
    }
}

} // namespace reluva
