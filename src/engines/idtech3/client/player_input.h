// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/cvars.h"
#include "common/input_actions.h"
#include "common/system.h"
#include "engines/idtech3/games.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>

namespace reluva::idtech3 {

/**
 * The player's input as Quake III's client turns it into commands: keys
 * run their bindings, the engine's +buttons ("forward", "attack"...) held
 * while a key holding them is; the view turned by the mouse and keys; and
 * from those, the command's angles, buttons and movement.
 */
class PlayerInput {
public:
    /**
     * Runs a key's binding (`line`), pressed or released: "+name" holds the
     * engine's button while the key is down, or runs the client game's
     * +name/-name pair through `command`; other commands run on the press.
     */
    void runBinding(const std::string &line, int32_t key, bool down,
                    const std::function<void(const std::string &)> &command);
    /** Whether any key holds the engine's button ("forward", "attack"...). */
    bool held(const char *button) const;
    /** Lets go of every button, whatever keys hold them. */
    void releaseAll();
    /** Release gameplay output but retain physical state across menus/text. */
    void suspend();
    /**
     * The controls Reluva's bindings can take over: the held commands, and
     * those running a command once (choosing a weapon...); native commands
     * remain authoritative unless explicitly overridden in Reluva.
     * @param jediOutcast With Jedi Outcast's own (GameInfo::namedButtons and
     *     spNamedButtons, its Force powers, saber and items), each mode
     *     taking those it has.
     */
    static std::vector<input::Action> inputActions(bool jediOutcast = false);
    /** The command a key runs for action `id`, as the game's config binds it, in lower case ("+forward", "weapon 1"). */
    static std::string nativeCommand(const std::string &id);
    /** Which mode's controls configureActions() takes; multiplayer's unless set. */
    void setSinglePlayer(bool singlePlayer);
    /** The commands controls pressed since the last call ran, to run now in the order pressed. */
    std::vector<std::string> takeCommands();
    /** Configure only explicit launcher overrides, including empty/unbound values. */
    void configureActions(const std::map<std::string, std::string> &settings);
    /** Explicit gameplay bindings that reserve native joystick inputs. */
    const std::vector<std::string> &reservedJoystickBindings() const { return _reservedJoystickBindings; }
    /** Observe physical input across contexts; only dispatch in gameplay. */
    void actionEvent(const Event &ev, bool playing);
    /** Native gameplay sources claimed by explicit shared mappings. */
    bool reservesKey(uint32_t key) const { return input::reservesNativeKey(_reservedJoystickBindings, key); }
    bool reservesToken(const std::string &token) const {
        return input::reservesNativeBinding(_reservedJoystickBindings, token, {});
    }
    void addGameplayMouse(float dx, float dy) {
        addMouse(input::unreservedMouseMotion(_reservedJoystickBindings, 'x', dx),
                 input::unreservedMouseMotion(_reservedJoystickBindings, 'y', dy));
    }
    /** Retire mapped short presses only after a user command is built. */
    void consumeActionPulses() { _actionPulses.clear(); }
    /** Resolve held actions and calibrated devices before building the user command. */
    void updateActions(System &sys, bool playing);
    /** Reconcile current physical state after controller sampling. */
    void reconcileActions();
    /** The buttons held, each with the keys holding it. */
    const std::map<std::string, std::set<int32_t>> &buttons() const { return _buttons; }

    /**
     * The joystick's analog axes this frame, -127 to 127 (JoystickInput):
     * x turns the view (with +strafe, steps sideways), y moves forward
     * and back (with +mlook, looks up and down), as the original's.
     */
    void setJoystick(int32_t x, int32_t y) {
        _joyX = x;
        _joyY = y;
    }
    /** The mouse moved (pixels), added up until the next turn(). */
    void addMouse(float dx, float dy) {
        _mouseX += dx;
        _mouseY += dy;
    }
    /**
     * Turns the view by the mouse moved and the keys held over `dtMs`, at
     * the original's settings: sensitivity, m_yaw, m_pitch, m_filter,
     * cl_freelook (else +mlook to look up and down), cl_yawspeed and
     * cl_pitchspeed degrees a second, times cl_anglespeedkey with +speed;
     * with +strafe, left and right step instead of turning.
     */
    void turn(const CvarStore &cvars, int32_t dtMs);
    // degrees
    float yaw = 0;
    float pitch = 0;

    /**
     * A command as the game takes it: where the player looks (65536 to a
     * turn), the game's button bits held, and movement (-127 to 127).
     */
    struct Command {
        std::array<int32_t, 3> angles{};
        int32_t buttons = 0;
        int8_t forward = 0;
        int8_t right = 0;
        int8_t up = 0;
    };
    /**
     * The command for this moment, running unless +speed is held with
     * cl_run 1 (the default), or the reverse.
     */
    Command command(const CvarStore &cvars, const GameInfo &game) const;

    /** Whether `name` is one of the engine's buttons (not the client game's). */
    static bool isButton(const std::string &name);
    // The game's own held commands (GameInfo::namedButtons), held as
    // buttons are.
    void setNamedButtons(std::map<std::string, int> named) { _named = std::move(named); }

private:
    input::Resolver _actions;
    std::set<std::string> _overridden;
    std::set<std::string> _actionPulses;
    std::set<std::string> _observedActions;
    std::vector<std::string> _reservedJoystickBindings;
    bool _actionsFocused = true;
    bool _actionsArmed = false;
    void releaseActions(bool preserveHeld = false);
    std::map<std::string, std::set<int32_t>> _buttons; // and the keys holding each
    std::map<std::string, int> _named;
    std::map<std::string, std::string> _commands; // a control's command, for those running one
    std::vector<std::string> _commandsDue;
    bool _singlePlayer = false;
    void pressed(const std::string &name);
    // moved since the last turn
    float _mouseX = 0;
    float _mouseY = 0;
    // the last turn's, for m_filter
    float _lastMouseX = 0;
    float _lastMouseY = 0;
    // the joystick's analog axes
    int32_t _joyX = 0;
    int32_t _joyY = 0;
};

} // namespace reluva::idtech3
