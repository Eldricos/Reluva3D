// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"
#include "common/system.h"
#include "engines/platformer/game/world.h"

#include <map>
#include <string>
#include <vector>

namespace reluva::platformer {

/**
 * The game's controls, for the launcher's Game Controls: playing, in its
 * menus, and the second player's, in a context of their own so that both
 * sets are read at once.
 */
std::vector<input::Action> controlActions();

/** The second player's context: their keys and controller (pad2:, axis2:). */
constexpr const char *kPlayer2Context = "player_2";

/** A control as the game's Controls page lists it. */
struct BoundControl {
    std::string label;               // the action's, as the launcher's Game Controls names it
    std::string context;             // "play", "menu" or kPlayer2Context
    std::vector<std::string> inputs; // what it's bound to now, named for the screen; empty when nothing is
    std::string name = {};           // the action's id, for its words: "control.<name>"
};

/**
 * Every control, in controlActions()'s order, with what it's bound to: the
 * launcher's bindings in `settings`, as ControlInput reads them, else the
 * defaults.
 */
std::vector<BoundControl> boundControls(const std::map<std::string, std::string> &settings);

/**
 * An input as the Controls page names it: "key:LeftCtrl" is "Left Ctrl",
 * "pad:GamepadFaceDown" "Pad A", "axis:0-" "Stick Left"; one it doesn't
 * know is shown as it is.
 */
std::string inputName(const std::string &token);

/** What a menu is told to do. */
enum class MenuKey { kUp, kDown, kLeft, kRight, kAccept, kBack, kCount };

/**
 * The player's controls through the launcher's bindings: as the World's
 * Controls each tick in play, and as key presses, repeated while held, in
 * the menus. In play, a key, mouse button, gamepad button, or joystick
 * button or hat pressed counts for the next tick even if let go before
 * it; a gamepad's tap between two frames counts where the System tells of
 * it (System::takeGamepadPresses); axes count only as they're held when
 * read. With two players, the second's are their context's actions and
 * any of player 2's inputs (pad2:, axis2:) bound to the first's; the
 * menus are the first player's.
 */
class ControlInput {
public:
    /** Sets up the bindings from the game's settings. */
    void configure(const std::map<std::string, std::string> &settings);
    /** How many are playing, 1 or 2: the second player's controls are read only with 2. */
    void setPlayers(int players);
    /** Playing or in the menus: what's held is let go on changing. */
    void setPlaying(bool playing);
    /** Takes an event, before the frame is read. */
    void event(const Event &event);
    /** Reads the controllers and works out the frame's presses; then poll the events of the next. */
    void frame(System &sys, uint64_t millis);

    /**
     * The controls for the World's next tick, in play: what's held, and
     * what was pressed since the last tick, though let go since. Taking
     * them forgets the latter.
     * @param player 0 for the first player, 1 for the second (none with one playing).
     */
    Controls takeControls(int player = 0);
    /** Whether the status window or the menu was newly asked for, in play. */
    ///@{
    bool statusPressed() const { return _statusPressed; }
    bool menuPressed() const { return _menuPressed; }
    ///@}
    /** Whether a menu key was pressed (or held long enough to repeat) this frame. */
    bool pressed(MenuKey key) const { return _pressed[size_t(key)]; }
    /** Whether any key or button was newly pressed this frame, for "press a key". */
    bool anyPressed() const { return _any; }
    /** Forgets what's held: after a dialog, say, so that its key isn't taken again. */
    void clear();

private:
    void latch();
    void readPad(System &sys, const GamepadState *first, uint32_t firstTaps);

    input::Resolver _resolver;
    input::Resolver _second; // the second player's moves
    int _players = 1;
    bool _playing = false;
    Controls _moveSeen[2];    // pressed since the last tick, by player
    Controls _moveWas[2];     // held at the last frame read with a pad
    bool _statusSeen = false; // pressed since the last frame
    bool _menuSeen = false;
    bool _statusWas = false;
    bool _menuWas = false;
    bool _statusPressed = false;
    bool _menuPressed = false;
    bool _held[size_t(MenuKey::kCount)] = {};
    uint64_t _repeatAt[size_t(MenuKey::kCount)] = {};
    bool _pressed[size_t(MenuKey::kCount)] = {};
    bool _anyEvent = false;
    bool _any = false;
    bool _dropTaps = false; // the pads' presses next taken were before clear()
};

} // namespace reluva::platformer
