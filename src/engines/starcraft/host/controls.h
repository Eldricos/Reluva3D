// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::starcraft {

/** The game's controls, as the launcher's Game Controls lists them (docs/engines/starcraft/systems/controls.md). */
std::vector<input::Action> controlActions();

/**
 * Turns the window's input into the game's, through the controls as the
 * player has bound them. The game's own keys and buttons go to it as they
 * are, but for those moved to another input; an input the game doesn't
 * have for an action presses the game's own key for it.
 *
 * Keys and the mouse's buttons are translated only in play: in a menu, or
 * while a message or a name is typed, they're the game's as they are. A
 * controller moves the pointer, clicks and leaves menus everywhere.
 */
class Controls {
public:
    /** Where the game's input goes, as Player::input takes it. */
    using Send = std::function<void(const Event &)>;

    /** @param settings the game's, as GameTarget::settings has them: its bindings. */
    Controls(const std::map<std::string, std::string> &settings, Send send);

    /** An event from the window. */
    void event(const Event &ev);
    /**
     * Each tick: the controllers' state (none where one isn't there), and
     * the pointer moved for the time since the last.
     * @param now in milliseconds.
     * @param inPlay whether the game takes commands (Player::takesCommands).
     * @param width,height the picture's size, which the pointer stays in.
     */
    void update(uint64_t now, const std::array<std::optional<GamepadState>, 2> &pads, bool inPlay, int width,
                int height);
    /** Lets go of everything held, as before a pause. */
    void release();

private:
    struct Chord {
        uint32_t key = key::kUnknown;
        uint16_t mods = 0;
        bool anyShift = false; // Shift with it is still it: it queues the order
        bool operator==(const Chord &) const = default;
    };
    struct Bound {
        size_t control = 0; // in the table of controls
        std::string context;
        std::string id;
        std::vector<Chord> keys; // besides the game's own
        std::vector<MouseButton> buttons;
        std::set<uint32_t> keysHeld;
        std::set<MouseButton> buttonsHeld;
        bool pressed = false; // as last given to the game
        uint64_t pressedAt = 0;
        uint16_t withMods = 0; // the modifiers the game is to see with its key
    };

    static Chord chordOf(const std::string &token);
    static bool matches(const Chord &chord, uint32_t key, uint16_t mods);
    void key(const Event &ev);
    void button(const Event &ev);
    void movePointer(float dt, int width, int height);
    void sync();
    void press(Bound &bound, bool down);
    void syncModifiers();
    void sendKey(uint32_t key, bool down);
    void sendButton(MouseButton button, bool down);
    float value(const std::string &context, const std::string &id) const;
    void letGo();

    Send _send;
    std::map<std::string, input::Resolver> _resolvers; // by context: everything but keys and the mouse's buttons
    std::vector<Bound> _bound;
    std::vector<Chord> _movedKeys; // the game's own that no longer do anything
    std::set<MouseButton> _movedButtons;
    std::set<uint32_t> _keysPassed; // held, and given to the game as they are
    std::set<MouseButton> _buttonsPassed;
    std::set<uint32_t> _modifierKeys; // held on the keyboard
    uint16_t _modsSent = 0;
    float _x = 320; // the pointer, in the picture
    float _y = 240;
    uint64_t _now = 0;
    bool _timed = false;
    bool _focused = true;
    bool _inPlay = false;
    bool _armed = false;
};

} // namespace reluva::starcraft
