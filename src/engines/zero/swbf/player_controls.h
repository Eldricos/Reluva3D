// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"
#include "engines/zero/swbf/profile.h"

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero::swbf {

/** What the player set in Reluva's Game Controls, by input::bindingKey(). */
using BindingSettings = std::map<std::string, std::string>;

/** Every control, for Game Controls (docs/engines/zero/games/swbf/systems/controls.md). */
const std::vector<input::Action> &inputActions();

/**
 * The actions of one context that the player set in Game Controls; those
 * they left alone are the game's own keys' to do.
 */
class BoundActions {
public:
    BoundActions() = default;
    BoundActions(const std::string &context, const BindingSettings &settings);

    /** Whether the player set it, to nothing perhaps. */
    bool has(const std::string &id) const { return _set.count(id) != 0; }
    /** Whether an input is for one of these, and so not for the game's own keys. */
    bool reserves(const Event &event) const;
    /** Takes in an event or the controller's state; null without one. */
    ///@{
    void take(const Event &event);
    void take(const GamepadState *pad);
    ///@}
    /** How far it's held, 0 to 1; with a sign for one that goes both ways. The mouse's motion isn't in it. */
    float value(const std::string &id) const;
    /** Whether it has been pressed since the last forget(). */
    bool pressed(const std::string &id) const { return _pressed.count(id) != 0; }
    /** How far the mouse moved for it since the last forget(). */
    float motion(const std::string &id) const;
    /** What's left of a mouse's motion that none of these uses. */
    float leftOf(char axis, float moved) const;
    /** Forgets what was pressed and moved, but not what's held. */
    void forget();
    /** Lets go of everything: what's still held counts once it has been let go of and pressed again. */
    void clear();

private:
    void note();
    float strongest(const std::string &id) const;

    std::set<std::string> _set;
    std::vector<std::string> _tokens;
    // A key alone counts whatever's held with it, as the game's own keys do; and Shift+F only so.
    input::Resolver _alone;
    input::Resolver _exact;
    input::Resolver _mouse;
    std::set<std::string> _held;
    std::set<std::string> _pressed;
    std::set<std::string> _muted; // still held since clear()
    bool _justCleared = false;
};

/** What the player holds and pressed in a battle, by the game's own keys and Game Controls. */
class PlayerControls {
public:
    /** Whose keys count: Profile::keys has them for each. */
    enum class Mode : uint8_t { kFoot, kVehicle, kFlyer };

    /** What a control does: its number in Profile::keys. */
    enum class Action : uint8_t {
        kFire = 0,
        kFireOther = 1,
        kJump = 2,
        kPosture = 3,
        kZoom = 4,
        kView = 5,
        kReload = 6,
        kUse = 7,
        kNext = 12,
        kLast = 13,
        kNextOther = 14,
        kLastOther = 15,
        kPlayers = 17,
        kChat = 18,
        kTeamChat = 19,
        kMap = 28,
        kRight = 35,
        kLeft = 36,
        kForward = 37,
        kBack = 38,
        kTurnRight = 39,
        kTurnLeft = 40,
        kLookUp = 41,
        kLookDown = 42,
    };

    explicit PlayerControls(const BindingSettings &settings = {});

    /** Takes in an event or the controller's state; null without one. */
    ///@{
    void take(const Event &event);
    void take(const GamepadState *pad);
    ///@}
    /** Lets go of everything (BoundActions::clear). */
    void clear();
    /** Forgets what was pressed and moved, but not what's held. */
    void forget();
    void setMode(Mode mode);
    Mode mode() const { return _mode; }

    /** How far it's held, 0 to 1. */
    float amount(const Profile &profile, Action action) const;
    /** Whether it's held, and whether it was pressed since the last forget(). */
    ///@{
    bool holds(const Profile &profile, Action action) const { return amount(profile, action) > 0; }
    bool pressed(const Profile &profile, Action action) const;
    ///@}
    /** How far the mouse moved to turn and to look, right and down, since the last forget(). */
    std::pair<float, float> motion() const;
    /** How far what isn't a mouse is held to turn right and to look down, -1 to 1; the player may have looking flipped. */
    std::pair<float, float> turning(const Profile &profile) const;

private:
    void press(ControlCode code);
    bool isIn(const std::vector<ControlCode> &codes, const Profile &profile, Action action) const;
    const BoundActions *boundOf(Action action) const;
    const BoundActions &own() const { return _bound[size_t(_mode)]; }

    Mode _mode = Mode::kFoot;
    std::vector<ControlCode> _held;
    std::vector<ControlCode> _pressed;
    std::pair<float, float> _motion{};
    std::array<BoundActions, kControlModes + 1> _bound; // each mode's, and those of all
};

/**
 * Turns what Game Controls gives the menus, and the pause menu's key in a
 * battle, into the keys and clicks that the menus know.
 */
class MenuControls {
public:
    explicit MenuControls(const BindingSettings &settings = {});

    /**
     * @param inMenus Whether there's a pointer, or else a battle being fought.
     * @param isTyping Whether what's typed is text, so that only what isn't a key counts.
     * @return What the menus and the battle are to have in its place.
     */
    std::vector<Event> take(const Event &event, bool inMenus, bool isTyping);
    /** The same for the controller's state; null without one. */
    std::vector<Event> take(const GamepadState *pad, float seconds, bool inMenus);

private:
    BoundActions &layer(bool inMenus);
    void send(std::vector<Event> &out, bool inMenus);
    Event at(EventType type) const;

    BoundActions _menus;
    BoundActions _battle;
    bool _wasInMenus = true;
    std::set<std::string> _sent; // what's down for the menus
    float _x = 0;                // the pointer
    float _y = 0;
};

} // namespace reluva::zero::swbf
