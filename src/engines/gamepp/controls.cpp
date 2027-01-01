// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/controls.h"

#include "engines/gamepp/formats/keyboard.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace reluva::gamepp {

namespace {

constexpr const char *kCamera = "camera";
constexpr const char *kUnits = "units";
constexpr const char *kOrders = "orders";
constexpr const char *kGame = "game";

constexpr float kDeadZone = 0.15f;
constexpr int32_t kByKey = -1; // the scripts ask for the key itself, whatever the list says

/** One of keyboard.txt's. */
struct KeyAction {
    int32_t number; ///< In the list, or kByKey.
    uint32_t key;   ///< As it ships.
    const char *id;
    const char *label;
    const char *heading;
    const char *binding;
};
constexpr KeyAction kKeyActions[] = {
    {0, 'A', "left", "Move Left", kCamera, "key:A"},
    {1, 'D', "right", "Move Right", kCamera, "key:D"},
    {2, 'W', "forward", "Move Forward", kCamera, "key:W"},
    {3, 'S', "back", "Move Back", kCamera, "key:S"},
    {4, 'Z', "up", "Move Up", kCamera, "key:Z"},
    {5, 'C', "down", "Move Down", kCamera, "key:C"},
    {6, 'Q', "turn_left", "Turn Left", kCamera, "key:Q"},
    {7, 'E', "turn_right", "Turn Right", kCamera, "key:E"},
    {8, 'R', "look_behind", "Look Behind", kCamera, "key:R"},
    {9, 'G', "zoom_in", "Zoom In", kCamera, "key:G"},
    {10, 'B', "zoom_out", "Zoom Out", kCamera, "key:B"},
    {11, 'V', "unit_view", "View from Unit", kCamera, "key:V"},
    {12, 'X', "default_angle", "Default Angle", kCamera, "key:X"},
    {kByKey, ' ', "last_speaker", "Go to Last Speaker", kCamera, "key:Space"},
    {13, 'Y', "next_unit", "Next Unit", kUnits, "key:Y"},
    {18, 0xbf, "select_all", "Select All Nearby", kUnits, "key:Slash"},
    {19, 0x78, "select_infantry", "Select Anti-Infantry Nearby", kUnits, "key:F9"},
    {20, 0x79, "select_armor", "Select Anti-Armor Nearby", kUnits, "key:F10"},
    {21, 0x7a, "select_air", "Select Anti-Air Nearby", kUnits, "key:P"}, // F11 is the launcher's
    {22, 'I', "select_flying", "Select Flying Nearby", kUnits, "key:I"},
    {23, 'F', "next_leader", "Next Leader", kUnits, "key:F"},
    {24, '0', "group_0", "Group 0", kUnits, "key:0"},
    {25, '1', "group_1", "Group 1", kUnits, "key:1"},
    {26, '2', "group_2", "Group 2", kUnits, "key:2"},
    {27, '3', "group_3", "Group 3", kUnits, "key:3"},
    {28, '4', "group_4", "Group 4", kUnits, "key:4"},
    {29, '5', "group_5", "Group 5", kUnits, "key:5"},
    {30, '6', "group_6", "Group 6", kUnits, "key:6"},
    {31, '7', "group_7", "Group 7", kUnits, "key:7"},
    {32, '8', "group_8", "Group 8", kUnits, "key:8"},
    {33, '9', "group_9", "Group 9", kUnits, "key:9"},
    {kByKey, 0x70, "belligerent", "Belligerent", kOrders, "key:F1"},
    {kByKey, 0x71, "defensive", "Defensive", kOrders, "key:F2"},
    {kByKey, 0x72, "guard", "Guard", kOrders, "key:F3"},
    {kByKey, 0x73, "peaceful", "Peaceful", kOrders, "key:F4"},
    {kByKey, 0x74, "stop", "Stop", kOrders, "key:F5"},
    {kByKey, 0x75, "patrol", "Patrol", kOrders, "key:F6"},
    {kByKey, 0x76, "unload", "Unload All", kOrders, "key:F7"},
    {kByKey, 0x77, "deploy", "Deploy", kOrders, "key:F8"},
    {38, 'T', "second_weapon", "Secondary Weapon", kOrders, "key:T"},
    {kByKey, 0x2e, "destroy", "Destroy Selected", kOrders, "key:Delete"},
    {kByKey, 0x24, "ground_forces", "Command Center", kOrders, "key:Home"},
    {kByKey, 0x23, "air_forces", "Airfield", kOrders, "key:End"},
    {42, 'J', "builder_shuttle", "Builder Shuttle", kOrders, "key:J"},
    {43, 'K', "light_shuttle", "Light Shuttle", kOrders, "key:K"},
    {44, 'L', "heavy_shuttle", "Heavy Shuttle", kOrders, "key:L"},
    {45, 'U', "probot", "Probot", kOrders, "key:U"},
    {46, 'H', "tyderium", "Tyderium Shuttle", kOrders, "key:H"},
    {kByKey, 0x09, "panel", "Show or Hide the Panel", kGame, "key:Tab"},
    {49, 'O', "objectives", "Objectives", kGame, "key:O"},
    {kByKey, 0x1b, "pause", "Pause Menu, or Skip", kGame, "key:Escape"},
};

struct ButtonAction {
    NativeGame::Button button;
    const char *id;
    const char *label;
    const char *binding;
};
constexpr ButtonAction kButtonActions[] = {
    {NativeGame::Button::kLeft, "select", "Select, or Order", "mouse:left"},
    {NativeGame::Button::kRight, "turn", "Turn the Camera", "mouse:right"},
    {NativeGame::Button::kMiddle, "middle", "Middle Button", "mouse:middle"},
};

constexpr const char *kPushes[] = {"pointer_left", "pointer_right", "pointer_up", "pointer_down"};
constexpr const char *kPushLabels[] = {"Pointer Left", "Pointer Right", "Pointer Up", "Pointer Down"};
constexpr const char *kPushBindings[] = {"axis:0-", "axis:0+", "axis:1-", "axis:1+"};

} // namespace

std::vector<input::Action> controlActions() {
    std::vector<input::Action> out;
    for (size_t i = 0; i < std::size(kPushes); ++i)
        out.push_back({kPushes[i], kPushLabels[i], kGame, {kPushBindings[i]}, true});
    for (const ButtonAction &a : kButtonActions)
        out.push_back({a.id, a.label, kGame, {a.binding}});
    for (const KeyAction &a : kKeyActions)
        out.push_back({a.id, a.label, a.heading, {a.binding}});
    return out;
}

Controls::Controls(const std::map<std::string, std::string> &settings) {
    std::vector<input::Action> actions = controlActions();
    std::map<std::string, std::string> bindings;
    for (input::Action &a : actions) {
        const auto set = settings.find(input::bindingKey(a));
        const std::vector<std::string> tokens =
            set != settings.end() ? input::bindings(set->second) : a.defaultBindings;
        _bound.insert(_bound.end(), tokens.begin(), tokens.end());
        // The headings are for the player: all of them count at the same time.
        a.context = kGame;
        bindings[input::bindingKey(a)] = input::encodeBindings(tokens);
    }
    _resolver.configure(actions, bindings);
    _resolver.setContext(kGame);
    for (const KeyAction &a : kKeyActions)
        _keys.push_back(a.key);
    _held.resize(std::size(kButtonActions) + std::size(kKeyActions));
}

void Controls::setKeyboard(const std::vector<int32_t> &keys) {
    for (size_t i = 0; i < std::size(kKeyActions); ++i)
        if (const int32_t n = kKeyActions[i].number; n >= 0 && size_t(n) < keys.size() && keys[size_t(n)] != kNoKey)
            _keys[i] = uint32_t(keys[size_t(n)]);
}

bool Controls::isChord(const Event &event) const {
    return event.mods != 0 && std::any_of(_bound.begin(), _bound.end(), [&](const std::string &token) {
               return token.starts_with("key:") && token.find('+') != std::string::npos &&
                      input::reservesNativeKey({token}, event.key);
           });
}

bool Controls::event(const Event &event) {
    Event given = event;
    switch (event.type) {
    case EventType::kKeyDown:
    case EventType::kKeyUp:
        // The game itself asks for Ctrl with a key, as to make a group.
        if (!isChord(event))
            given.mods = 0;
        _resolver.event(given);
        return input::reservesNativeKey(_bound, event.key);
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        _resolver.event(given);
        // Each button is an action of its own, whether or not it's still bound to it.
        return true;
    case EventType::kMouseWheel:
        _resolver.event(given);
        return input::reservesNativeBinding(_bound, event.wheelY > 0 ? "wheel:up" : "wheel:down", {});
    default:
        _resolver.event(given);
        return false;
    }
}

bool Controls::isAnActions(uint32_t virtualKey) const {
    return std::find(_keys.begin(), _keys.end(), virtualKey) != _keys.end();
}

void Controls::controllers(const std::array<const GamepadState *, 2> &pads) {
    for (size_t i = 0; i < pads.size(); ++i)
        _resolver.controller(int(i), pads[i]);
}

std::vector<Controls::Change> Controls::changes() {
    std::vector<Change> out;
    const auto look = [&](size_t which, const char *id, bool isKey, uint32_t code) {
        const bool down = std::abs(_resolver.value(id)) >= 0.5f;
        if (down == _held[which])
            return;
        _held[which] = down;
        out.push_back({isKey, code, down});
    };
    for (size_t i = 0; i < std::size(kButtonActions); ++i)
        look(i, kButtonActions[i].id, false, uint32_t(kButtonActions[i].button));
    for (size_t i = 0; i < std::size(kKeyActions); ++i)
        look(std::size(kButtonActions) + i, kKeyActions[i].id, true, _keys[i]);
    // The wheel's turn is for one call alone.
    _resolver.beginFrame();
    return out;
}

std::array<float, 2> Controls::push() const {
    const auto amount = [&](const char *id) {
        const float v = std::min(std::abs(_resolver.value(id)), 1.0f);
        return v < kDeadZone ? 0.0f : v;
    };
    return {amount(kPushes[1]) - amount(kPushes[0]), amount(kPushes[3]) - amount(kPushes[2])};
}

} // namespace reluva::gamepp
