// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"
#include "engines/jedi/formats/settings.h"
#include "engines/jedi/game/automap.h"
#include "engines/jedi/game/control_list.h"
#include "engines/jedi/game/joystick.h"
#include "engines/jedi/world/player.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * The keyboard, the mouse and a controller in a mission: what the player's
 * hands do, by the game's settings
 * (docs/engines/jedi/games/darkforces/formats/jedi-cfg.md), or by the
 * launcher's where it has inputs of its own for a control. Those are then
 * all of that control's, and do nothing else.
 */
class MissionControls {
public:
    /** @param bindings The launcher's settings for the game. */
    explicit MissionControls(const std::map<std::string, std::string> &bindings = {});

    /** Takes the keys, the buttons and the mouse's sensitivity from them. */
    void set(const GameSettings &settings);

    /** What the player did. */
    void handle(const Event &event);
    /** The controller's state, if there's one, once what they did is handled. @param clock In ticks. */
    void read(const GamepadState *pad, uint32_t clock);
    /** As if they had let go of everything. */
    void release();

    /** The controls that are done once, in the order they were done since the last time. */
    std::vector<Control> takeCommands();
    /**
     * What their hands do now, and how far the mouse has gone since the last time.
     * @param areArrowsTheirs Not when they move the map.
     */
    PlayerControls take(bool areArrowsTheirs = true);
    /** What they do to the map, if it's shown (0x127c2). */
    Automap::Controls mapControls() const;

private:
    // What does an action of the mouse's, by its number in the settings.
    enum Input : uint8_t {
        kNothing,
        kAcross,
        kDownwards,
        kAcrossSlowly,
        kDownwardsSlowly,
        kLeft,
        kRight,
        kMiddle,
        kInputs
    };
    // How far the mouse has gone, in the driver's steps, not taken yet.
    struct Way {
        double across = 0;
        double down = 0;
    };

    bool isOurs(Control control) const { return _isOurs[size_t(control)]; }
    bool isTaken(const char *input) const { return input::reservesNativeBinding(_inputs, input, {}); }
    /** Whether a control is being done, by the settings that count for it. */
    bool isDone(Control control) const;
    /** The same by the launcher's, for those that are ours. */
    ///@{
    bool isOursDone(Control control) const;
    /** From -1 to 1, of what isn't the mouse. */
    float placeOf(Control control) const;
    ///@}
    void press(const Event &event);
    void moveMouse(float x, float y);
    void addMouse(PlayerControls &controls, bool isStrafing);
    void addStick(PlayerControls &controls, bool isStrafing) const;

    // The launcher's.
    std::array<bool, kControls> _isOurs{};
    std::array<std::vector<std::string>, kControls> _bound;
    std::vector<std::string> _inputs; // of all of ours
    input::Resolver _keys;            // whatever Shift, Ctrl and Alt do
    input::Resolver _chords;          // with them, as in Ctrl+F
    bool _isAltDown = false;
    std::array<bool, kControls> _wasDone{};
    std::array<Way, kControls> _ways{};

    // The game's.
    std::array<uint8_t, 25> _keyboard{};
    std::array<uint8_t, 16> _mouse{};
    std::array<uint8_t, 16> _joystickActions{};
    bool _hasJoystick = false;
    double _across = 0; // how many of the driver's steps one of the mouse's makes
    double _down = 0;
    std::array<bool, 128> _isDown{}; // by scan code
    std::array<bool, kInputs> _isPressed{};
    Way _way;
    Joystick _joystick;

    std::vector<Control> _commands;
};

} // namespace reluva::jedi
