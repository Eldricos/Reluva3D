// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/client/player_input.h"

#include "engines/idtech3/client/bindings.h"

#include "common/fs.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>
#include <cstdlib>

namespace reluva::idtech3 {

namespace {

// An angle in degrees as usercmd_t carries it: 65536 to a full turn.
int32_t toShort(float degrees) {
    return int32_t(std::lround(degrees * 65536.0f / 360.0f)) & 0xffff;
}

float setting(const CvarStore &cvars, const char *name, float fallback) {
    return cvars.find(name) ? cvars.value(name) : fallback;
}

// A control that runs one of the game's commands once, on the press, as a
// key bound to it does.
struct CommandAction {
    const char *id;
    const char *label;
    const char *command;
    bool jediOutcast; // Jedi Outcast's only
    int modes;        // kSingle, kMulti or both
};
constexpr int kSingle = 1;
constexpr int kMulti = 2;
constexpr int kBoth = kSingle | kMulti;

const std::vector<CommandAction> &commandActions() {
    // Quake III's client game commands, which both games keep (Elite
    // Force's cgame.qvm adds weapnext, eliteforce syscalls.md); Jedi
    // Outcast's generic commands, multiplayer's numbered ones
    // (jk2/systems/console.md); and single player's quick save and load
    // (sp-saves.md). forcenext, forceprev and saberAttackCycle in single
    // player are from the released source, not traced in jk2sp.exe.
    static const std::vector<CommandAction> kActions{
        {"weapnext", "Next Weapon", "weapnext", false, kBoth},
        {"weapprev", "Previous Weapon", "weapprev", false, kBoth},
        {"weapon1", "Weapon 1", "weapon 1", false, kBoth},
        {"weapon2", "Weapon 2", "weapon 2", false, kBoth},
        {"weapon3", "Weapon 3", "weapon 3", false, kBoth},
        {"weapon4", "Weapon 4", "weapon 4", false, kBoth},
        {"weapon5", "Weapon 5", "weapon 5", false, kBoth},
        {"weapon6", "Weapon 6", "weapon 6", false, kBoth},
        {"weapon7", "Weapon 7", "weapon 7", false, kBoth},
        {"weapon8", "Weapon 8", "weapon 8", false, kBoth},
        {"weapon9", "Weapon 9", "weapon 9", false, kBoth},
        {"forcenext", "Next Force Power", "forcenext", true, kBoth},
        {"forceprev", "Previous Force Power", "forceprev", true, kBoth},
        {"saberattackcycle", "Saber Style", "saberAttackCycle", true, kBoth},
        {"force_throw", "Force Push (Multiplayer)", "force_throw", true, kMulti},
        {"force_pull", "Force Pull (Multiplayer)", "force_pull", true, kMulti},
        {"force_speed", "Force Speed (Multiplayer)", "force_speed", true, kMulti},
        {"force_heal", "Force Heal (Multiplayer)", "force_heal", true, kMulti},
        {"force_protect", "Force Protect (Multiplayer)", "force_protect", true, kMulti},
        {"force_absorb", "Force Absorb (Multiplayer)", "force_absorb", true, kMulti},
        {"use_bacta", "Use Bacta (Multiplayer)", "use_bacta", true, kMulti},
        {"use_seeker", "Use Seeker (Multiplayer)", "use_seeker", true, kMulti},
        {"use_sentry", "Use Sentry (Multiplayer)", "use_sentry", true, kMulti},
        {"use_field", "Use Forcefield (Multiplayer)", "use_field", true, kMulti},
        {"zoom", "Zoom (Multiplayer)", "zoom", true, kMulti},
        {"quicksave", "Quick Save (Single Player)", "save quik*", true, kSingle},
        {"quickload", "Quick Load (Single Player)", "load quik", true, kSingle}};
    return kActions;
}

} // namespace

std::vector<input::Action> PlayerInput::inputActions(bool jediOutcast) {
    std::vector<input::Action> actions{{"forward", "Move Forward", "gameplay", {}, false},
                                       {"back", "Move Backward", "gameplay", {}, false},
                                       {"moveleft", "Strafe Left", "gameplay", {}, false},
                                       {"moveright", "Strafe Right", "gameplay", {}, false},
                                       {"moveup", "Jump / Move Up", "gameplay", {}, false},
                                       {"movedown", "Crouch / Move Down", "gameplay", {}, false},
                                       {"attack", "Primary Attack", "gameplay", {}, false},
                                       {"altattack", "Alternate Attack", "gameplay", {}, false},
                                       {"speed", "Walk / Run Modifier", "gameplay", {}, false},
                                       {"left", "Turn Left", "gameplay", {}, false},
                                       {"right", "Turn Right", "gameplay", {}, false},
                                       {"lookup", "Look Up", "gameplay", {}, false},
                                       {"lookdown", "Look Down", "gameplay", {}, false},
                                       {"strafe", "Strafe Modifier", "gameplay", {}, false},
                                       {"mlook", "Mouse Look Modifier", "gameplay", {}, false}};
    if (jediOutcast) {
        // Raven's held commands (GameInfo::namedButtons, spNamedButtons);
        // those only one mode has say which.
        const std::vector<input::Action> raven{{"use", "Use", "gameplay", {}, false},
                                               {"useforce", "Use Force Power", "gameplay", {}, false},
                                               {"force_grip", "Force Grip", "gameplay", {}, false},
                                               {"force_lightning", "Force Lightning", "gameplay", {}, false},
                                               {"force_drain", "Force Drain (Multiplayer)", "gameplay", {}, false},
                                               {"block", "Block (Single Player)", "gameplay", {}, false},
                                               {"walk", "Walk (Single Player)", "gameplay", {}, false},
                                               {"taunt", "Taunt (Multiplayer)", "gameplay", {}, false}};
        actions.insert(actions.end(), raven.begin(), raven.end());
    }
    for (const CommandAction &c : commandActions())
        if (jediOutcast || !c.jediOutcast)
            actions.push_back({c.id, c.label, "gameplay", {}, false});
    return actions;
}

std::string PlayerInput::nativeCommand(const std::string &id) {
    for (const CommandAction &c : commandActions())
        if (id == c.id)
            return fs::toLower(c.command);
    return "+" + id;
}

void PlayerInput::setSinglePlayer(bool singlePlayer) {
    _singlePlayer = singlePlayer;
}

std::vector<std::string> PlayerInput::takeCommands() {
    return std::exchange(_commandsDue, {});
}

void PlayerInput::pressed(const std::string &name) {
    if (const auto it = _commands.find(name); it != _commands.end())
        _commandsDue.push_back(it->second);
}

void PlayerInput::configureActions(const std::map<std::string, std::string> &settings) {
    releaseAll();
    _overridden.clear();
    _commands.clear();
    _reservedJoystickBindings.clear();
    const bool jedi = !_named.empty();
    for (const CommandAction &c : commandActions())
        if ((jedi || !c.jediOutcast) && (c.modes & (_singlePlayer ? kSingle : kMulti)))
            _commands[c.id] = c.command;
    std::vector<input::Action> actions;
    for (const auto &action : inputActions(jedi))
        // An action this mode hasn't (Jedi Outcast's other mode's) does nothing here.
        if ((isButton(action.id) || _named.count(action.id) || _commands.count(action.id)) &&
            settings.count("binding." + action.context + "." + action.id)) {
            _overridden.insert(action.id);
            const auto tokens = input::bindings(settings.at("binding." + action.context + "." + action.id));
            _reservedJoystickBindings.insert(_reservedJoystickBindings.end(), tokens.begin(), tokens.end());
            actions.push_back(action);
            actions.back().exclusive = true;
        }
    _actions.configure(actions, settings);
    _actions.setContext("gameplay");
}

void PlayerInput::releaseActions(bool preserveHeld) {
    for (const auto &name : _overridden)
        _buttons[name].erase(-1);
    _actionPulses.clear();
    _commandsDue.clear();
    _observedActions.clear();
    if (preserveHeld)
        _actions.beginFrame();
    else
        _actions.clear();
    _actionsArmed = false;
}

void PlayerInput::releaseAll() {
    _buttons.clear();
    releaseActions();
    _joyX = _joyY = 0;
    _mouseX = _mouseY = _lastMouseX = _lastMouseY = 0;
}

void PlayerInput::suspend() {
    _buttons.clear();
    releaseActions(true);
    _joyX = _joyY = 0;
    _mouseX = _mouseY = _lastMouseX = _lastMouseY = 0;
}

void PlayerInput::actionEvent(const Event &ev, bool playing) {
    if (ev.type == EventType::kFocusLost) {
        _actionsFocused = false;
        releaseAll();
        return;
    }
    if (ev.type == EventType::kFocusGained) {
        _actionsFocused = true;
        releaseAll();
        return;
    }
    if (ev.type == EventType::kJoyRemoved && ev.joyPlayer == 0)
        _joyX = _joyY = 0;
    if (_overridden.empty())
        return;
    if (!_actionsFocused)
        return;
    if (!playing) {
        releaseActions(true);
        _actions.event(ev);
        return;
    }
    _actions.event(ev);
    if (ev.type == EventType::kJoyRemoved) {
        // Do not carry commands from a disconnected device into the next tick.
        releaseActions(true);
        return;
    }
    if (_actionsArmed) {
        for (const auto &name : _overridden) {
            const bool down = _actions.value(name) != 0;
            if (down) {
                _buttons[name].insert(-1);
                if (_observedActions.insert(name).second) {
                    _actionPulses.insert(name);
                    pressed(name);
                }
            } else {
                _buttons[name].erase(-1);
                _observedActions.erase(name);
            }
        }
    }
    if (ev.type == EventType::kMouseWheel) {
        _actions.clearWheel();
        for (const auto &name : _overridden)
            if (_actions.value(name) == 0) {
                _buttons[name].erase(-1);
                _observedActions.erase(name);
            }
    }
}

void PlayerInput::updateActions(System &sys, bool playing) {
    if (_overridden.empty())
        return;
    if (!playing || !_actionsFocused) {
        releaseActions(_actionsFocused);
        return;
    }
    input::BindingAliases aliases;
    if (sys.normalizedJoystickEvents())
        for (int player = 0; player < 2; ++player)
            input::addNormalizedEventAliases(aliases, player);
    _actions.setBindingAliases(std::move(aliases));
    for (int player = 0; player < 2; ++player) {
        GamepadState pad;
        _actions.controller(player, sys.readGamepad(player, pad) ? &pad : nullptr);
    }
    reconcileActions();
}

void PlayerInput::reconcileActions() {
    if (!_actionsFocused)
        return;
    bool neutral = true;
    for (const auto &name : _overridden)
        neutral &= _actions.value(name) == 0;
    // A control held across a menu or focus transition must be released
    // before it can begin a new gameplay action.
    if (!_actionsArmed)
        _actionsArmed = neutral;
    for (const auto &name : _overridden) {
        if (_actionsArmed && _actions.value(name) != 0) {
            _buttons[name].insert(-1);
            if (_observedActions.insert(name).second) {
                _actionPulses.insert(name);
                pressed(name);
            }
        } else {
            _buttons[name].erase(-1);
            _observedActions.erase(name);
        }
    }
    _actions.beginFrame();
    // Transient mouse motion must not leave a held button after the frame.
    for (const auto &name : _overridden)
        if (_actions.value(name) == 0) {
            _buttons[name].erase(-1);
            _observedActions.erase(name);
        }
}

bool PlayerInput::isButton(const std::string &name) {
    static const char *const kButtons[] = {"forward", "back",      "moveleft", "moveright", "moveup", "movedown",
                                           "left",    "right",     "lookup",   "lookdown",  "speed",  "strafe",
                                           "attack",  "altattack", "mlook",    "klook"};
    for (const char *b : kButtons)
        if (name == b)
            return true;
    return name.rfind("button", 0) == 0 && name.size() > 6 && name.size() <= 8 &&
           std::isdigit(static_cast<unsigned char>(name[6]));
}

void PlayerInput::runBinding(const std::string &line, int32_t key, bool down,
                             const std::function<void(const std::string &)> &command) {
    for (const std::string &text : splitCommands(line)) {
        const std::vector<std::string> w = splitCommand(text);
        if (w.empty())
            continue;
        if (w[0][0] == '+' || w[0][0] == '-') {
            if (w[0][0] == '-')
                continue; // a key bound to "-x" alone does nothing useful
            const std::string name = fs::toLower(w[0].substr(1));
            if (isButton(name) || _named.count(name)) {
                // Preserve compound/mod-specific bindings: only a standalone
                // native command is replaced by a launcher override.
                if (_overridden.count(name) && key > 0 && splitCommands(line).size() == 1 && w.size() == 1)
                    continue;
                if (down)
                    _buttons[name].insert(key);
                else
                    _buttons[name].erase(key);
            } else {
                std::string pair = (down ? "+" : "-") + name;
                for (size_t i = 1; i < w.size(); ++i)
                    pair += " " + w[i];
                command(pair);
            }
            continue;
        }
        if (down)
            command(text);
    }
}

bool PlayerInput::held(const char *button) const {
    const auto it = _buttons.find(button);
    return _actionPulses.count(button) || (it != _buttons.end() && !it->second.empty());
}

void PlayerInput::turn(const CvarStore &cvars, int32_t dtMs) {
    float mx = _mouseX;
    float my = _mouseY;
    _mouseX = _mouseY = 0;
    if (setting(cvars, "m_filter", 0) != 0) {
        const float px = mx;
        const float py = my;
        mx = (mx + _lastMouseX) / 2;
        my = (my + _lastMouseY) / 2;
        _lastMouseX = px;
        _lastMouseY = py;
    } else {
        _lastMouseX = _lastMouseY = 0;
    }
    // Degrees per unit moved are the sensitivity times m_yaw and m_pitch
    // (negative m_pitch: inverted); m_filter averages this move with the
    // last. Moving the mouse up looks up: pitch counts downwards.
    const float sensitivity = setting(cvars, "sensitivity", 5);
    yaw -= mx * sensitivity * setting(cvars, "m_yaw", 0.022f);
    if (setting(cvars, "cl_freelook", 1) != 0 || held("mlook"))
        pitch += my * sensitivity * setting(cvars, "m_pitch", 0.022f);
    const float keyScale = (held("speed") ? setting(cvars, "cl_anglespeedkey", 1.5f) : 1.0f) * float(dtMs) / 1000.0f;
    if (!held("strafe"))
        yaw += float(held("left") - held("right")) * setting(cvars, "cl_yawspeed", 140) * keyScale;
    pitch += float(held("lookdown") - held("lookup")) * setting(cvars, "cl_pitchspeed", 140) * keyScale;
    // The joystick, as the original (CL_JoystickMove): its x at a
    // hundredth of cl_yawspeed per step of 127, unless strafing; its y
    // looks only with +mlook held (otherwise it moves; command()).
    if (!held("strafe"))
        yaw += setting(cvars, "cl_yawspeed", 140) * 0.01f * float(_joyX) * keyScale;
    if (held("mlook"))
        pitch += setting(cvars, "cl_pitchspeed", 140) * 0.01f * float(_joyY) * keyScale;
    // Not held within straight up and down here: the game keeps the view
    // there, adding its own offset (the player state's delta angles, set
    // when spawning to face the spawn point's way). Holding the command's
    // pitch as well would leave the view stuck above level whenever that
    // offset points upwards. Kept to a turn either way, as it wraps anyway.
    pitch = std::remainder(pitch, 360.0f);
}

PlayerInput::Command PlayerInput::command(const CvarStore &cvars, const GameInfo &game) const {
    Command cmd;
    cmd.angles = {toShort(pitch), toShort(yaw), 0};
    if (held("attack"))
        cmd.buttons |= game.buttonAttack;
    if (held("altattack"))
        cmd.buttons |= game.buttonAltAttack;
    const auto addButton = [&](const std::string &name) {
        if (name.rfind("button", 0) == 0)
            cmd.buttons |= int32_t(uint32_t(1) << std::clamp(std::atoi(name.c_str() + 6), 0, 31));
        else if (const auto it = _named.find(name); it != _named.end())
            cmd.buttons |= int32_t(uint32_t(1) << std::clamp(it->second, 0, 31));
    };
    for (const auto &[name, keys] : _buttons)
        if (!keys.empty())
            addButton(name);
    for (const auto &name : _actionPulses)
        addButton(name);
    const int speed = (cvars.find("cl_run") ? cvars.integer("cl_run") != 0 : true) != held("speed") ? 127 : 64;
    int side = held("moveright") - held("moveleft");
    if (held("strafe"))
        side += held("right") - held("left");
    int forward = std::clamp(speed * (held("forward") - held("back")), -127, 127);
    side = std::clamp(speed * side, -127, 127);
    // The joystick's, added to the keys' (CL_JoystickMove).
    if (held("strafe"))
        side = std::clamp(side + _joyX, -127, 127);
    if (!held("mlook"))
        forward = std::clamp(forward + _joyY, -127, 127);
    cmd.forward = int8_t(forward);
    cmd.right = int8_t(side);
    cmd.up = int8_t(std::clamp(speed * (held("moveup") - held("movedown")), -127, 127));
    return cmd;
}

} // namespace reluva::idtech3
