// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/controls.h"

#include "engines/strata/app/canvas.h"
#include "common/config.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::strata {

std::vector<input::Action> controls() {
    auto play = [](const char *id, const char *label, std::vector<std::string> keys, bool analogue = false) {
        input::Action a;
        a.id = id;
        a.label = label;
        a.context = kPlayContext;
        a.defaultBindings = std::move(keys);
        a.analogue = analogue;
        return a;
    };
    auto menu = [](const char *id, const char *label, std::vector<std::string> keys) {
        input::Action a;
        a.id = id;
        a.label = label;
        a.context = kMenuContext;
        a.defaultBindings = std::move(keys);
        return a;
    };
    return {
        play("forward", "Move Forward", {"key:W", "key:UpArrow", "axis:1-"}),
        play("back", "Move Back", {"key:S", "key:DownArrow", "axis:1+"}),
        play("strafe_left", "Step Left", {"key:A", "axis:0-"}),
        play("strafe_right", "Step Right", {"key:D", "axis:0+"}),
        play("turn_left", "Turn Left", {"key:LeftArrow", "axis:2-"}),
        play("turn_right", "Turn Right", {"key:RightArrow", "axis:2+"}),
        play("look_up", "Look Up", {"key:PageUp", "axis:3-"}),
        play("look_down", "Look Down", {"key:PageDown", "axis:3+"}),
        play("center_view", "Centre View", {"key:End", "pad:GamepadR3"}),
        play("mouse_turn", "Turn (Mouse)", {"motion:x"}, true),
        play("mouse_look", "Look Up and Down (Mouse)", {"motion:y"}, true),
        play("fire", "Fire", {"mouse:left", "key:LeftCtrl", "axis:5+"}),
        play("use", "Use and Open", {"key:E", "key:Enter", "pad:GamepadFaceLeft"}),
        play("jump", "Jump", {"key:Space", "pad:GamepadFaceDown"}),
        play("crouch", "Crouch (Held)", {"key:C", "pad:GamepadFaceRight"}),
        play("run", "Run (Held)", {"key:LeftShift", "pad:GamepadL3"}),
        play("weapon_1", "Fists", {"key:1"}),
        play("weapon_2", "Pistol", {"key:2"}),
        play("weapon_3", "Scattergun", {"key:3"}),
        play("weapon_4", "Autorifle", {"key:4"}),
        play("weapon_5", "Plasma Gun", {"key:5"}),
        play("weapon_6", "Rocket Launcher", {"key:6"}),
        play("next_weapon", "Next Weapon", {"wheel:up", "pad:GamepadR1"}),
        play("prev_weapon", "Previous Weapon", {"wheel:down", "pad:GamepadL1"}),
        play("use_item", "Use Item", {"key:R", "pad:GamepadFaceUp"}),
        play("next_item", "Next Item", {"key:RightBracket", "pad:GamepadDpadRight"}),
        play("prev_item", "Previous Item", {"key:LeftBracket", "pad:GamepadDpadLeft"}),
        play("automap", "Map", {"key:Tab", "pad:GamepadBack"}),
        play("map_zoom_in", "Map Zoom In", {"key:Equal", "key:KeypadAdd"}),
        play("map_zoom_out", "Map Zoom Out", {"key:Minus", "key:KeypadSubtract"}),
        play("quicksave", "Quicksave", {"key:F6"}),
        play("quickload", "Quickload", {"key:F9"}),
        play("pause_menu", "Menu", {"key:Escape", "pad:GamepadStart"}),
        play("say", "Say (Network Game)", {"key:T"}),
        menu("menu_up", "Up", {"key:UpArrow", "key:W", "pad:GamepadDpadUp", "axis:1-"}),
        menu("menu_down", "Down", {"key:DownArrow", "key:S", "pad:GamepadDpadDown", "axis:1+"}),
        menu("menu_left", "Less", {"key:LeftArrow", "key:A", "pad:GamepadDpadLeft"}),
        menu("menu_right", "More", {"key:RightArrow", "key:D", "pad:GamepadDpadRight"}),
        menu("menu_select", "Choose", {"key:Enter", "key:Space", "pad:GamepadFaceDown"}),
        menu("menu_back", "Back", {"key:Escape", "key:Backspace", "pad:GamepadFaceRight"}),
    };
}

namespace {

int toInt(const std::string &s, int fallback, int low, int high) {
    if (s.empty())
        return fallback;
    char *end = nullptr;
    const long v = std::strtol(s.c_str(), &end, 10);
    return end == s.c_str() ? fallback : std::clamp(int(v), low, high);
}

bool toBool(const std::string &s, bool fallback) {
    return s.empty() ? fallback : s != "0" && s != "false" && s != "off";
}

// The options the launcher sets too, by its setting and the file's key.
constexpr std::pair<const char *, const char *> kShared[] = {{"strata_detail", "detail"},
                                                             {"strata_always_run", "always_run"},
                                                             {"strata_autoaim", "autoaim"},
                                                             {"strata_mouse_look", "mouse_look"},
                                                             {"strata_brightness", "brightness"}};

// The file's key for the launcher's own value of an option, as it was when the file was written.
std::string launcherKey(const char *key) {
    return std::string("launcher_") + key;
}

} // namespace

void Options::load(const std::map<std::string, std::string> &settings, const std::filesystem::path &file) {
    auto get = [&](const char *key) {
        const auto it = settings.find(key);
        return it == settings.end() ? std::string() : it->second;
    };
    const std::string d = get("strata_detail");
    detail = d == "low" ? 0 : d == "full" ? 2 : detail;
    alwaysRun = toBool(get("strata_always_run"), alwaysRun);
    autoaim = toBool(get("strata_autoaim"), autoaim);
    mouseLook = toBool(get("strata_mouse_look"), mouseLook);
    brightness = toInt(get("strata_brightness"), brightness, 0, kMaxBrightness);
    fromLauncher.clear();
    for (const auto &[setting, key] : kShared)
        fromLauncher[key] = get(setting);

    Config ini;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec) || ini.load(file))
        return;
    const std::string s = "options";
    // Changed in the launcher since the game saved it: the launcher's wins, and the file is written again to
    // say so, or changing the launcher back would bring the game's old value back with it.
    bool launcherChanged = false;
    const auto mine = [&](const char *key) {
        const bool same = ini.get(s, launcherKey(key)) == fromLauncher[key];
        launcherChanged = launcherChanged || !same;
        return same;
    };
    if (mine("detail"))
        detail = toInt(ini.get(s, "detail"), detail, 0, 2);
    fov = toInt(ini.get(s, "fov"), fov, 60, 120);
    sensitivity = toInt(ini.get(s, "sensitivity"), sensitivity, 1, 10);
    invertMouse = toBool(ini.get(s, "invert_mouse"), invertMouse);
    if (mine("always_run"))
        alwaysRun = toBool(ini.get(s, "always_run"), alwaysRun);
    if (mine("autoaim"))
        autoaim = toBool(ini.get(s, "autoaim"), autoaim);
    if (mine("mouse_look"))
        mouseLook = toBool(ini.get(s, "mouse_look"), mouseLook);
    crosshair = toBool(ini.get(s, "crosshair"), crosshair);
    showFps = toBool(ini.get(s, "show_fps"), showFps);
    effectsVolume = toInt(ini.get(s, "effects_volume"), effectsVolume, 0, 100);
    musicVolume = toInt(ini.get(s, "music_volume"), musicVolume, 0, 100);
    if (mine("brightness"))
        brightness = toInt(ini.get(s, "brightness"), brightness, 0, kMaxBrightness);
    viewBob = toInt(ini.get(s, "view_bob"), viewBob, 0, 100) / 25 * 25;
    lessFlashing = toBool(ini.get(s, "less_flashing"), lessFlashing);
    textSize = toInt(ini.get(s, "text_size"), textSize, 100, 150) / 25 * 25;
    captions = toBool(ini.get(s, "captions"), captions);
    classicRules = toBool(ini.get(s, "classic_rules"), classicRules);
    if (const std::string name = ini.get(s, "net_name"); !name.empty())
        netName = name;
    meetingServer = ini.get(s, "meeting_server");
    if (launcherChanged)
        save(file);
}

void Options::save(const std::filesystem::path &file) const {
    Config ini;
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    ini.load(file);
    const std::string s = "options";
    ini.set(s, "detail", std::to_string(detail));
    ini.set(s, "fov", std::to_string(fov));
    ini.set(s, "sensitivity", std::to_string(sensitivity));
    ini.set(s, "invert_mouse", invertMouse ? "1" : "0");
    ini.set(s, "always_run", alwaysRun ? "1" : "0");
    ini.set(s, "autoaim", autoaim ? "1" : "0");
    ini.set(s, "mouse_look", mouseLook ? "1" : "0");
    ini.set(s, "crosshair", crosshair ? "1" : "0");
    ini.set(s, "show_fps", showFps ? "1" : "0");
    ini.set(s, "effects_volume", std::to_string(effectsVolume));
    ini.set(s, "music_volume", std::to_string(musicVolume));
    ini.set(s, "brightness", std::to_string(brightness));
    ini.set(s, "view_bob", std::to_string(viewBob));
    ini.set(s, "less_flashing", lessFlashing ? "1" : "0");
    ini.set(s, "text_size", std::to_string(textSize));
    ini.set(s, "captions", captions ? "1" : "0");
    ini.set(s, "classic_rules", classicRules ? "1" : "0");
    ini.set(s, "net_name", netName);
    ini.set(s, "meeting_server", meetingServer);
    for (const auto &[setting, key] : kShared) {
        const auto it = fromLauncher.find(key);
        ini.set(s, launcherKey(key), it == fromLauncher.end() ? std::string() : it->second);
    }
    ini.save();
}

} // namespace reluva::strata
