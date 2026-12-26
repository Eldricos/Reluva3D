// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/player_controls.h"

#include "engines/zero/swbf/shell.h"
#include "engines/zero/swbf/shell_state.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <optional>

namespace reluva::zero::swbf {

namespace {

using Action = PlayerControls::Action;

constexpr const char *kContexts[] = {"soldier", "vehicle", "flyer", "battle"};
constexpr const char *kMenus = "menus";

struct Known {
    Action action;
    const char *id;
    const char *label;
    const char *vehicleLabel; // where that differs
    std::vector<std::string> keys;
    bool analogue = false;
    std::vector<std::string> flyerKeys = {}; // where those differ
};

const std::vector<Known> &known() {
    static const std::vector<Known> kKnown = {
        {Action::kForward, "forward", "Move Forward", "Throttle Up", {"key:W", "key:UpArrow"}, true},
        {Action::kBack, "back", "Move Backward", "Throttle Down", {"key:S", "key:DownArrow"}, true},
        {Action::kLeft, "left", "Strafe Left", nullptr, {"key:A", "key:LeftArrow"}, true, {"key:LeftArrow"}},
        {Action::kRight, "right", "Strafe Right", nullptr, {"key:D", "key:RightArrow"}, true, {"key:RightArrow"}},
        {Action::kTurnLeft, "turn_left", "Turn Left", nullptr, {}, true, {"key:A"}},
        {Action::kTurnRight, "turn_right", "Turn Right", nullptr, {}, true, {"key:D"}},
        {Action::kLookUp, "look_up", "Look Up", "Pitch Up", {}, true},
        {Action::kLookDown, "look_down", "Look Down", "Pitch Down", {}, true},
        {Action::kFire, "fire", "Primary Fire", nullptr, {"mouse:left"}},
        {Action::kFireOther, "fire_other", "Secondary Fire", nullptr, {"mouse:right", "key:RightAlt"}},
        {Action::kNext, "next_weapon", "Next Primary Weapon", "Next Seat", {"key:F", "wheel:up"}},
        {Action::kLast, "last_weapon", "Previous Primary Weapon", "Previous Seat", {"wheel:down"}},
        {Action::kNextOther, "next_other", "Next Secondary Weapon", nullptr, {"key:G"}},
        {Action::kLastOther, "last_other", "Previous Secondary Weapon", nullptr, {}},
        {Action::kReload, "reload", "Reload", nullptr, {"key:R", "key:Enter"}},
        {Action::kZoom, "zoom", "Zoom", nullptr, {"key:Z", "mouse:middle"}},
        {Action::kJump, "jump", "Jump", "Take Off / Land", {"key:Space"}},
        {Action::kPosture, "crouch", "Crouch / Lie Down", nullptr, {"key:C", "key:RightCtrl"}},
        {Action::kUse, "use", "Enter Vehicle", "Leave Vehicle", {"key:E", "key:Keypad0"}},
    };
    return kKnown;
}

// Those that do the same wherever the player is.
const std::vector<Known> &knownOfAll() {
    static const std::vector<Known> kKnown = {
        {Action::kView, "view", "Change View", nullptr, {"key:Q"}},
        {Action::kMap, "map", "Map", nullptr, {"key:M"}},
        {Action::kPlayers, "players", "Player List", nullptr, {"key:Tab"}},
        {Action::kChat, "chat", "Chat", nullptr, {"key:T"}},
        {Action::kTeamChat, "team_chat", "Team Chat", nullptr, {"key:Y"}},
    };
    return kKnown;
}

const Known *find(const std::vector<Known> &in, Action action) {
    const auto it = std::ranges::find_if(in, [action](const Known &k) { return k.action == action; });
    return it == in.end() ? nullptr : &*it;
}

input::Action declare(const std::string &context, const std::string &id, const std::string &label,
                      std::vector<std::string> keys, bool analogue = false) {
    input::Action out;
    out.context = context;
    out.id = id;
    out.label = label;
    out.defaultBindings = std::move(keys);
    out.analogue = analogue;
    return out;
}

// A menu's or battle's action, and the event it's sent as.
struct Sent {
    const char *id;
    uint32_t key;
    MouseButton button;
};
constexpr Sent kMenuEvents[] = {{"select", 0, MouseButton::kLeft},
                                {"confirm", key::kReturn, MouseButton::kNone},
                                {"back", key::kEscape, MouseButton::kNone}};
constexpr Sent kBattleEvents[] = {{"pause", key::kEscape, MouseButton::kNone}};

std::optional<std::string> tokenOf(const Event &event) {
    switch (event.type) {
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        return event.button == MouseButton::kLeft    ? "mouse:left"
               : event.button == MouseButton::kRight ? "mouse:right"
                                                     : "mouse:middle";
    case EventType::kMouseWheel:
        return event.wheelY > 0 ? "wheel:up" : "wheel:down";
    default:
        return {};
    }
}

bool isKey(const Event &event) {
    return event.type == EventType::kKeyDown || event.type == EventType::kKeyUp;
}

// The control an event is of a key, button or the wheel.
ControlCode controlOf(const Event &event) {
    switch (event.type) {
    case EventType::kKeyDown:
    case EventType::kKeyUp:
        return controlOfKey(event.key);
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        return controlOfButton(event.button);
    case EventType::kMouseWheel:
        return event.wheelY == 0 ? kNoControl : controlOfWheel(event.wheelY > 0);
    default:
        return kNoControl;
    }
}

} // namespace

const std::vector<input::Action> &inputActions() {
    static const std::vector<input::Action> kActions = [] {
        std::vector<input::Action> out;
        for (int mode = 0; mode < kControlModes; ++mode) {
            const std::string context = kContexts[mode];
            const bool isFlyer = mode == int(PlayerControls::Mode::kFlyer);
            for (const Known &k : known()) {
                if (mode > 0 && k.action == Action::kPosture)
                    continue;
                // Only flyers have other keys, and turning by keys at first.
                const bool other = isFlyer && !k.flyerKeys.empty();
                out.push_back(declare(context, k.id, mode > 0 && k.vehicleLabel ? k.vehicleLabel : k.label,
                                      other ? k.flyerKeys : k.keys, k.analogue));
            }
            out.push_back(declare(context, "turn", "Turn", {"motion:x"}, true));
            out.push_back(declare(context, "look", mode > 0 ? "Pitch" : "Look Up / Down", {"motion:y"}, true));
        }
        for (const Known &k : knownOfAll())
            out.push_back(declare("battle", k.id, k.label, k.keys));
        out.push_back(declare("battle", "pause", "Pause Menu", {"key:Escape"}));
        out.push_back(declare(kMenus, "select", "Select", {"mouse:left"}));
        out.push_back(declare(kMenus, "confirm", "Confirm / Spawn", {"key:Enter"}));
        out.push_back(declare(kMenus, "back", "Back", {"key:Escape"}));
        out.push_back(declare(kMenus, "scroll_up", "Scroll Up", {"wheel:up"}));
        out.push_back(declare(kMenus, "scroll_down", "Scroll Down", {"wheel:down"}));
        out.push_back(declare(kMenus, "pointer_x", "Pointer Left / Right", {"motion:x"}, true));
        out.push_back(declare(kMenus, "pointer_y", "Pointer Up / Down", {"motion:y"}, true));
        return out;
    }();
    return kActions;
}

BoundActions::BoundActions(const std::string &context, const BindingSettings &settings) {
    std::vector<input::Action> set;
    BindingSettings mouse;
    BindingSettings rest;
    for (const input::Action &action : inputActions()) {
        const std::string key = input::bindingKey(action);
        const auto it = settings.find(key);
        if (action.context != context || it == settings.end())
            continue;
        _set.insert(action.id);
        set.push_back(action);
        std::vector<std::string> moved;
        std::vector<std::string> others;
        for (const std::string &token : input::bindings(it->second)) {
            _tokens.push_back(token);
            (token.starts_with("motion:") ? moved : others).push_back(token);
        }
        mouse[key] = input::encodeBindings(moved);
        rest[key] = input::encodeBindings(others);
    }
    _alone.configure(set, rest);
    _exact.configure(set, rest);
    _mouse.configure(set, mouse);
    for (input::Resolver *each : {&_alone, &_exact, &_mouse})
        each->setContext(context);
}

bool BoundActions::reserves(const Event &event) const {
    if (isKey(event))
        return input::reservesNativeKey(_tokens, event.key);
    const auto token = tokenOf(event);
    return token && input::reservesNativeBinding(_tokens, *token, {});
}

void BoundActions::take(const Event &event) {
    if (_set.empty() || (event.type == EventType::kKeyDown && event.repeat))
        return;
    _exact.event(event);
    _mouse.event(event);
    Event alone = event;
    alone.mods = 0;
    _alone.event(alone);
    note();
}

void BoundActions::take(const GamepadState *pad) {
    if (_set.empty())
        return;
    _exact.controller(0, pad);
    _alone.controller(0, pad);
    if (std::exchange(_justCleared, false))
        for (const std::string &id : _set)
            if (_held.count(id) == 0 && strongest(id) != 0)
                _muted.insert(id);
    note();
}

float BoundActions::strongest(const std::string &id) const {
    const float a = _alone.value(id);
    const float b = _exact.value(id);
    return std::clamp(std::abs(a) > std::abs(b) ? a : b, -1.0f, 1.0f);
}

void BoundActions::note() {
    // As far as a stick has to be held for it to be pressed.
    constexpr float kPressed = 0.5f;
    for (const std::string &id : _set) {
        const float value = std::abs(strongest(id));
        if (value == 0)
            _muted.erase(id);
        if (value < kPressed || _muted.count(id) != 0)
            _held.erase(id);
        else if (_held.insert(id).second)
            _pressed.insert(id);
    }
}

float BoundActions::value(const std::string &id) const {
    return _muted.count(id) != 0 ? 0 : strongest(id);
}

float BoundActions::motion(const std::string &id) const {
    return _mouse.value(id);
}

float BoundActions::leftOf(char axis, float moved) const {
    return input::unreservedMouseMotion(_tokens, axis, moved);
}

void BoundActions::forget() {
    if (_set.empty())
        return;
    for (input::Resolver *each : {&_alone, &_exact, &_mouse})
        each->beginFrame();
    note(); // the wheel is let go of
    _pressed.clear();
}

void BoundActions::clear() {
    for (input::Resolver *each : {&_alone, &_exact, &_mouse})
        each->clear();
    _held.clear();
    _pressed.clear();
    _muted.clear();
    _justCleared = true;
}

PlayerControls::PlayerControls(const BindingSettings &settings) {
    for (size_t i = 0; i < _bound.size(); ++i)
        _bound[i] = BoundActions(kContexts[i], settings);
}

void PlayerControls::setMode(Mode mode) {
    _mode = mode;
}

void PlayerControls::press(ControlCode code) {
    std::erase(_held, code);
    _held.push_back(code);
    _pressed.push_back(code);
}

void PlayerControls::take(const Event &event) {
    if (event.type == EventType::kFocusLost)
        clear();
    for (BoundActions &each : _bound)
        each.take(event);
    if (event.type == EventType::kMouseMove) {
        const auto left = [&](char axis, const char *id, float moved) {
            return own().has(id) ? 0 : _bound.back().leftOf(axis, own().leftOf(axis, moved));
        };
        _motion.first += left('x', "turn", event.moveX);
        _motion.second += left('y', "look", event.moveY);
        return;
    }
    const ControlCode code = controlOf(event);
    if (code == kNoControl || event.repeat)
        return;
    const bool isUp = event.type == EventType::kKeyUp || event.type == EventType::kMouseUp;
    if (!isUp && !own().reserves(event) && !_bound.back().reserves(event))
        press(code);
    // The wheel can't be held.
    if (isUp || event.type == EventType::kMouseWheel)
        std::erase(_held, code);
}

void PlayerControls::take(const GamepadState *pad) {
    for (BoundActions &each : _bound)
        each.take(pad);
}

void PlayerControls::clear() {
    _held.clear();
    _pressed.clear();
    _motion = {};
    for (BoundActions &each : _bound)
        each.clear();
}

void PlayerControls::forget() {
    _pressed.clear();
    _motion = {};
    for (BoundActions &each : _bound)
        each.forget();
}

bool PlayerControls::isIn(const std::vector<ControlCode> &codes, const Profile &profile, Action action) const {
    const std::array<ControlCode, 2> &keys = profile.keys[size_t(_mode)][size_t(action)];
    return std::ranges::any_of(codes, [&](ControlCode code) { return code == keys[0] || code == keys[1]; });
}

const BoundActions *PlayerControls::boundOf(Action action) const {
    const Known *ofAll = find(knownOfAll(), action);
    const BoundActions &in = ofAll ? _bound.back() : own();
    const Known *k = ofAll ? ofAll : find(known(), action);
    return k && in.has(k->id) ? &in : nullptr;
}

float PlayerControls::amount(const Profile &profile, Action action) const {
    const BoundActions *bound = boundOf(action);
    if (!bound)
        return isIn(_held, profile, action) ? 1.0f : 0.0f;
    const Known *k = find(knownOfAll(), action);
    k = k ? k : find(known(), action);
    // The mouse can be moved for it too: as far as it goes in one look at it.
    const float moved = bound->motion(k->id) != 0 ? 1.0f : 0.0f;
    return std::max(std::abs(bound->value(k->id)), moved);
}

bool PlayerControls::pressed(const Profile &profile, Action action) const {
    const BoundActions *bound = boundOf(action);
    if (!bound)
        return isIn(_pressed, profile, action);
    const Known *k = find(knownOfAll(), action);
    return bound->pressed((k ? k : find(known(), action))->id);
}

std::pair<float, float> PlayerControls::motion() const {
    return {_motion.first + own().motion("turn"), _motion.second + own().motion("look")};
}

std::pair<float, float> PlayerControls::turning(const Profile &profile) const {
    const auto way = [&](float both, Action to, Action from) {
        return std::clamp(amount(profile, to) - amount(profile, from) + both, -1.0f, 1.0f);
    };
    const float flip = profile.flipped[size_t(_mode)] ? -1.0f : 1.0f;
    return {way(own().value("turn"), Action::kTurnRight, Action::kTurnLeft),
            way(own().value("look") * flip, Action::kLookDown, Action::kLookUp)};
}

MenuControls::MenuControls(const BindingSettings &settings) : _menus(kMenus, settings), _battle("battle", settings) {
}

BoundActions &MenuControls::layer(bool inMenus) {
    BoundActions &out = inMenus ? _menus : _battle;
    // What closed a menu, still held, isn't for the battle.
    if (std::exchange(_wasInMenus, inMenus) != inMenus)
        out.clear();
    return out;
}

Event MenuControls::at(EventType type) const {
    Event out;
    out.type = type;
    out.mouseX = int(_x);
    out.mouseY = int(_y);
    return out;
}

void MenuControls::send(std::vector<Event> &out, bool inMenus) {
    BoundActions &in = inMenus ? _menus : _battle;
    const auto each = [&](const Sent &sent, bool isOn) {
        const std::string id = sent.id;
        const bool wasDown = _sent.count(id) != 0;
        const bool isDown = isOn && (wasDown ? in.value(id) != 0 : in.pressed(id));
        if (isDown == wasDown)
            return;
        const bool isButton = sent.button != MouseButton::kNone;
        Event event = at(isButton ? (isDown ? EventType::kMouseDown : EventType::kMouseUp)
                                  : (isDown ? EventType::kKeyDown : EventType::kKeyUp));
        event.key = sent.key;
        event.button = sent.button;
        out.push_back(event);
        if (isDown)
            _sent.insert(id);
        else
            _sent.erase(id);
    };
    for (const Sent &sent : kMenuEvents)
        each(sent, inMenus);
    for (const Sent &sent : kBattleEvents)
        each(sent, !inMenus);
    if (!inMenus)
        return;
    for (const auto &[id, way] : {std::pair{"scroll_up", 1}, std::pair{"scroll_down", -1}})
        if (in.pressed(id)) {
            Event event = at(EventType::kMouseWheel);
            event.wheelY = way;
            out.push_back(event);
        }
}

std::vector<Event> MenuControls::take(const Event &event, bool inMenus, bool isTyping) {
    BoundActions &in = layer(inMenus);
    std::vector<Event> out;
    if (!isTyping || !isKey(event) || event.type == EventType::kKeyUp)
        in.take(event);
    // In a battle what's bound is PlayerControls' to know of; here only the key that's sent matters.
    const auto isFor = [&](const Sent &sent) {
        return in.has(sent.id) &&
               (isKey(event) ? event.key == sent.key
                             : (event.type == EventType::kMouseDown || event.type == EventType::kMouseUp) &&
                                   event.button == sent.button);
    };
    const bool isReplaced =
        inMenus ? std::ranges::any_of(kMenuEvents, isFor) || in.reserves(event) ||
                      (event.type == EventType::kMouseWheel && in.has(event.wheelY > 0 ? "scroll_up" : "scroll_down"))
                : std::ranges::any_of(kBattleEvents, isFor);
    if (event.type == EventType::kMouseMove && inMenus) {
        // One way may be another input's.
        const bool ownX = in.has("pointer_x");
        const bool ownY = in.has("pointer_y");
        _x = ownX ? std::clamp(_x + in.motion("pointer_x"), 0.0f, float(kShellWidth - 1)) : float(event.mouseX);
        _y = ownY ? std::clamp(_y + in.motion("pointer_y"), 0.0f, float(kShellHeight - 1)) : float(event.mouseY);
        Event moved = event;
        moved.mouseX = int(_x);
        moved.mouseY = int(_y);
        out.push_back(moved);
    } else if (!isReplaced || isTyping) {
        out.push_back(event);
    }
    if (inMenus && (event.type == EventType::kMouseDown || event.type == EventType::kMouseUp)) {
        _x = in.has("pointer_x") ? _x : float(event.mouseX);
        _y = in.has("pointer_y") ? _y : float(event.mouseY);
    }
    send(out, inMenus);
    in.forget();
    return out;
}

std::vector<Event> MenuControls::take(const GamepadState *pad, float seconds, bool inMenus) {
    constexpr float kPointerSpeed = 500; // of the menus' pixels a second, held all the way
    BoundActions &in = layer(inMenus);
    in.take(pad);
    std::vector<Event> out;
    if (inMenus) {
        const float x = in.value("pointer_x") * kPointerSpeed * seconds;
        const float y = in.value("pointer_y") * kPointerSpeed * seconds;
        if (x != 0 || y != 0) {
            _x = std::clamp(_x + x, 0.0f, float(kShellWidth - 1));
            _y = std::clamp(_y + y, 0.0f, float(kShellHeight - 1));
            Event moved = at(EventType::kMouseMove);
            moved.moveX = x;
            moved.moveY = y;
            out.push_back(moved);
        }
    }
    send(out, inMenus);
    in.forget();
    return out;
}

} // namespace reluva::zero::swbf
