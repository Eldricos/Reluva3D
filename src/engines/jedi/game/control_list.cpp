// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/control_list.h"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace reluva::jedi {

namespace {

constexpr const char *kContext = "mission";
constexpr int kNone = ControlInfo::kNowhere;

// The names, where INSTALL.EXE has one, are its own. Slow mode's key, Caps
// Lock, is one the launcher has no name for.
constexpr ControlInfo kList[] = {
    {Control::kForward, "forward", "Forward", 2, 2, kNone, "key:UpArrow;key:Keypad8;mouse:right"},
    {Control::kBackward, "backward", "Backward", 3, 3, kNone, "key:DownArrow;key:Keypad2"},
    {Control::kTurnLeft, "turn_left", "Turn Left", 1, kNone, kNone, "key:LeftArrow;key:Keypad4"},
    {Control::kTurnRight, "turn_right", "Turn Right", 0, kNone, kNone, "key:RightArrow;key:Keypad6"},
    {Control::kStrafeLeft, "strafe_left", "Strafe Left", 9, kNone, kNone, "key:Comma"},
    {Control::kStrafeRight, "strafe_right", "Strafe Right", 8, kNone, kNone, "key:Period"},
    {Control::kStrafeMode, "strafe_mode", "Strafe Mode", 16, 9, 8, "key:LeftAlt;key:RightAlt;mouse:middle"},
    {Control::kSpeedMode, "speed_mode", "Speed Mode", 4, 12, 12, "key:LeftShift"},
    {Control::kSlowMode, "slow_mode", "Slow Mode", 5, 13, 13},
    {Control::kFirePrimary, "fire_primary", "Fire Primary", 6, 11, 10, "key:LeftCtrl;key:RightCtrl;mouse:left"},
    {Control::kFireSecondary, "fire_secondary", "Fire Secondary", 7, kNone, 11, "key:Z"},
    {Control::kJump, "jump", "Jump", 14, 7, 6, "key:X"},
    {Control::kCrouch, "crouch", "Crouch", 12, 5, 4, "key:C"},
    {Control::kNudge, "nudge", "Nudge (Open, Push)", 13, 6, 5, "key:Space"},
    {Control::kViewUp, "view_up", "View Up", 21, kNone, kNone, "key:PageDown;key:Keypad3"},
    {Control::kViewDown, "view_down", "View Down", 22, kNone, kNone, "key:PageUp;key:Keypad9"},
    {Control::kCentreView, "centre_view", "Centre View", 15, 8, 7, "key:Keypad5"},
    {Control::kMoveMap, "move_map", "Move Map (Hold)", kNone, kNone, kNone, "key:`"},
    {Control::kMapUp, "map_up", "Move Map Up", kNone, kNone, kNone, "key:UpArrow;key:Keypad8"},
    {Control::kMapDown, "map_down", "Move Map Down", kNone, kNone, kNone, "key:DownArrow;key:Keypad2"},
    {Control::kMapLeft, "map_left", "Move Map Left", kNone, kNone, kNone, "key:LeftArrow;key:Keypad4"},
    {Control::kMapRight, "map_right", "Move Map Right", kNone, kNone, kNone, "key:RightArrow;key:Keypad6"},
    {Control::kZoomIn, "zoom_in", "Zoom Map In", kNone, kNone, kNone, "key:Equal"},
    {Control::kZoomOut, "zoom_out", "Zoom Map Out", kNone, kNone, kNone, "key:Minus"},
    {Control::kTurn, "turn", "Turn (Mouse or Stick)", kNone, 0, 0, "motion:x"},
    {Control::kWalk, "walk", "Walk (Mouse or Stick)", kNone, 1, 1, "motion:y"},
    {Control::kStep, "step_aside", "Step Aside (Mouse or Stick)", kNone, kNone, 3},
    {Control::kLook, "look", "Look Up or Down (Mouse or Stick)", kNone, kNone, 14},
    {Control::kWeapon1, "weapon_1", "Fists", kNone, kNone, kNone, "key:1"},
    {Control(28 + 1), "weapon_2", "Bryar Pistol", kNone, kNone, kNone, "key:2"},
    {Control(28 + 2), "weapon_3", "Stormtrooper Rifle", kNone, kNone, kNone, "key:3"},
    {Control(28 + 3), "weapon_4", "Thermal Detonator", kNone, kNone, kNone, "key:4"},
    {Control(28 + 4), "weapon_5", "Repeater Rifle", kNone, kNone, kNone, "key:5"},
    {Control(28 + 5), "weapon_6", "Fusion Cutter", kNone, kNone, kNone, "key:6"},
    {Control(28 + 6), "weapon_7", "Mines", kNone, kNone, kNone, "key:7"},
    {Control(28 + 7), "weapon_8", "Mortar", kNone, kNone, kNone, "key:8"},
    {Control(28 + 8), "weapon_9", "Concussion Rifle", kNone, kNone, kNone, "key:9"},
    {Control::kWeapon10, "weapon_10", "Assault Cannon", kNone, kNone, kNone, "key:0"},
    {Control::kLastWeapon, "last_weapon", "Last Weapon", kNone, kNone, kNone, "key:Backspace"},
    {Control::kPreviousWeapon, "previous_weapon", "Previous Weapon", kNone, kNone, kNone, "key:F9"},
    {Control::kNextWeapon, "next_weapon", "Next Weapon", kNone, kNone, kNone, "key:F10"},
    {Control::kStowWeapon, "stow_weapon", "Put Weapon Away", kNone, kNone, kNone, "key:F8"},
    {Control::kMountWeapons, "mount_weapons", "Automatic Mounting On or Off", kNone, kNone, kNone, "key:Alt+F8"},
    {Control::kDataPad, "data_pad", "PDA", kNone, kNone, kNone, "key:F1"},
    {Control::kGoggles, "goggles", "Infrared Goggles", kNone, kNone, kNone, "key:F2"},
    {Control::kCleats, "cleats", "Ice Cleats", kNone, kNone, kNone, "key:F3"},
    {Control::kMask, "mask", "Gas Mask", kNone, kNone, kNone, "key:F4"},
    {Control::kHeadlight, "headlight", "Headlight", kNone, kNone, kNone, "key:F5"},
    {Control::kHeadMoves, "head_moves", "Head Movement On or Off", kNone, kNone, kNone, "key:F6"},
    {Control::kStatusDisplay, "status_display", "Status Display On or Off", kNone, kNone, kNone, "key:F7"},
    {Control::kMap, "map", "Map", kNone, kNone, kNone, "key:Tab"},
    {Control::kMapLayers, "map_layers", "All Map Layers On or Off", kNone, kNone, kNone, "key:Alt+Tab"},
    {Control::kLayerUp, "layer_up", "Map Layer Up", kNone, kNone, kNone, "key:RightBracket"},
    {Control::kLayerDown, "layer_down", "Map Layer Down", kNone, kNone, kNone, "key:LeftBracket"},
    {Control::kSmallerScreen, "smaller_screen", "Smaller Screen", kNone, kNone, kNone, "key:Alt+Minus"},
    {Control::kLargerScreen, "larger_screen", "Larger Screen", kNone, kNone, kNone, "key:Alt+Equal"},
    {Control::kMenu, "menu", "Menu", kNone, kNone, kNone, "key:Escape"},
};
static_assert(int(Control::kWeapon1) == 28);
static_assert(std::size(kList) == kControls);
static_assert([] {
    for (size_t i = 0; i < std::size(kList); ++i)
        if (size_t(kList[i].control) != i)
            return false;
    return true;
}());

struct KeyName {
    uint8_t scanCode;
    std::vector<std::string> names;
};

const std::vector<KeyName> &keyList() {
    static const std::vector<KeyName> kKeys = [] {
        std::vector<KeyName> keys = {
            {0x0c, {"key:Minus"}},
            {0x0d, {"key:Equal"}},
            {0x0e, {"key:Backspace"}},
            {0x0f, {"key:Tab"}},
            {0x01, {"key:Escape"}},
            {0x1a, {"key:LeftBracket"}},
            {0x1b, {"key:RightBracket"}},
            {0x1c, {"key:Enter", "key:KeypadEnter"}},
            {0x1d, {"key:LeftCtrl", "key:RightCtrl"}},
            {0x29, {"key:`"}},
            {0x2a, {"key:LeftShift"}},
            {0x33, {"key:Comma"}},
            {0x34, {"key:Period"}},
            {0x35, {"key:Slash", "key:KeypadDivide"}},
            {0x36, {"key:RightShift"}},
            {0x37, {"key:KeypadMultiply"}},
            {0x38, {"key:LeftAlt", "key:RightAlt"}},
            {0x39, {"key:Space"}},
            {0x47, {"key:Home", "key:Keypad7"}},
            {0x48, {"key:UpArrow", "key:Keypad8"}},
            {0x49, {"key:PageUp", "key:Keypad9"}},
            {0x4a, {"key:KeypadSubtract"}},
            {0x4b, {"key:LeftArrow", "key:Keypad4"}},
            {0x4c, {"key:Keypad5"}},
            {0x4d, {"key:RightArrow", "key:Keypad6"}},
            {0x4e, {"key:KeypadAdd"}},
            {0x4f, {"key:End", "key:Keypad1"}},
            {0x50, {"key:DownArrow", "key:Keypad2"}},
            {0x51, {"key:PageDown", "key:Keypad3"}},
            {0x52, {"key:Insert", "key:Keypad0"}},
            {0x53, {"key:Delete", "key:KeypadDecimal"}},
        };
        const auto addRow = [&keys](uint8_t first, std::string_view row) {
            for (size_t i = 0; i < row.size(); ++i)
                keys.push_back({uint8_t(first + i), {std::string("key:") + row[i]}});
        };
        addRow(0x02, "1234567890");
        addRow(0x10, "QWERTYUIOP");
        addRow(0x1e, "ASDFGHJKL");
        addRow(0x2c, "ZXCVBNM");
        for (int i = 0; i < 10; ++i)
            keys.push_back({uint8_t(0x3b + i), {"key:F" + std::to_string(i + 1)}});
        return keys;
    }();
    return kKeys;
}

} // namespace

std::span<const ControlInfo> controlList() {
    return kList;
}

std::string bindingKeyOf(const ControlInfo &info) {
    return std::string("binding.") + kContext + "." + info.id;
}

std::vector<input::Action> controlActions() {
    std::vector<input::Action> actions;
    for (const ControlInfo &info : kList) {
        input::Action action;
        action.id = info.id;
        action.label = info.label;
        action.context = kContext;
        action.defaultBindings = input::bindings(info.defaults);
        action.analogue = isAnalogue(info.control);
        // The arrows move the map only while its own key is held, and then not the player.
        if (info.control >= Control::kMapUp && info.control <= Control::kMapRight)
            action.conflictContext = "map";
        for (const KeyName &key : keyList())
            if (key.names.size() > 1)
                action.boundTogether.push_back(key.names);
        actions.push_back(std::move(action));
    }
    return actions;
}

std::vector<std::string> keyNames(uint8_t scanCode) {
    const auto key = std::ranges::find(keyList(), scanCode, &KeyName::scanCode);
    return key == keyList().end() ? std::vector<std::string>{} : key->names;
}

uint8_t scanCodeOf(const std::vector<std::string> &names) {
    if (names.empty())
        return 0;
    for (const KeyName &key : keyList())
        if (std::ranges::all_of(names,
                                [&key](const std::string &name) { return std::ranges::count(key.names, name) != 0; }))
            return key.scanCode;
    return 0;
}

} // namespace reluva::jedi
