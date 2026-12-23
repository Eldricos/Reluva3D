// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/config.h"
#include "common/input_actions.h"
#include "engines/stawayteam/game/controls.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva {
class System;
}

namespace reluva::stawayteam {

/**
 * The game's actions as Game Controls lists them, in gameActions()' order:
 * a context for each of the keyboard screen's tabs, all of them active at
 * once on the map, and the game's own defaults.
 */
std::vector<input::Action> launcherActions();

/** The launcher's name for a key by its scan code (as Binding::key); empty if it has none. */
std::string scanToken(int scanCode);

/**
 * A binding as launcher tokens: its key, the mouse's, then the joystick's;
 * nullopt if any part of it has no token, so it can't be told whole.
 */
std::optional<std::vector<std::string>> bindingTokens(const Binding &binding);

/**
 * The binding launcher tokens make, as the keyboard screen could have made
 * it: one key, held with Ctrl, Shift or Alt at most, not one the game
 * keeps for itself; the middle button and the wheel; the joystick's
 * buttons, hat and stick. nullopt if the game can't hold them.
 */
std::optional<Binding> tokensBinding(const std::vector<std::string> &tokens);

/**
 * The game's bindings in options.ini, for synchronizing with the
 * launcher's. An action is offered only when the whole of its binding has
 * tokens; written, the others are left as they are.
 */
class OptionsBindingAdapter : public input::NativeBindingAdapter {
public:
    explicit OptionsBindingAdapter(std::filesystem::path file);
    input::BindingSnapshot readBindings() const override;
    bool storageUnchanged() const override;
    bool canApplyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) const override;
    bool applyBindings(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes) override;

private:
    bool prepare(const input::BindingSnapshot &expected, const input::BindingSnapshot &changes, Config &out) const;

    std::filesystem::path _path;
    Config _file;
    bool _readable = false;
};

/**
 * The actions the player has set in the launcher, read from whatever
 * they're bound to: each takes over from the game's own binding for it
 * (Controls::launcherOwned), the rest keep the game's.
 */
class LauncherBindings {
public:
    /** Takes the target's settings; marks the actions they set in `controls`. */
    void configure(const std::map<std::string, std::string> &settings, Controls &controls);
    bool empty() const { return _actions.empty(); }
    /** An event from the system. The joystick's directions made into buttons aren't wanted. */
    void event(const Event &ev);
    /** The controllers as they are now; then changes() for what they did. */
    void sample(System &sys);
    /**
     * The actions pressed (true) and let go (false) since last called, by
     * their index in gameActions(). One held as play starts does nothing
     * till let go.
     */
    std::vector<std::pair<size_t, bool>> changes();
    /** The keyboard's modifiers as last seen (keymod bits). */
    uint16_t mods() const { return _mods; }
    /** Lets go of everything, as the window loses the focus. */
    void clear();

private:
    input::Resolver _resolver;
    std::vector<size_t> _actions; // by the resolver's id
    std::vector<bool> _held;
    std::vector<std::pair<size_t, bool>> _released;
    bool _armed = false;
    uint16_t _mods = 0;
};

} // namespace reluva::stawayteam
