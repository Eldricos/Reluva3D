// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "engines/jedi/formats/settings.h"
#include "engines/jedi/game/automap.h"
#include "engines/jedi/world/player.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::jedi {

/**
 * The keyboard and the mouse in a mission: what the player's hands do, by
 * the keys and buttons in the game's settings
 * (docs/engines/jedi/games/darkforces/formats/jedi-cfg.md).
 */
class MissionControls {
public:
    /** Takes the keys, the buttons and the mouse's sensitivity from them. */
    void set(const GameSettings &settings);

    /** What the player did. */
    void handle(const Event &event);
    /** As if they had let go of everything. */
    void release();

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

    /** Whether a keyboard's or a mouse's action is being done, by its place among them. */
    ///@{
    bool isKeyDown(size_t action) const { return _isDown[_keys[action] & 0x7f]; }
    bool isButtonDown(size_t action) const { return _buttons[action] < kInputs && _isPressed[_buttons[action]]; }
    ///@}

    std::array<uint8_t, 25> _keys{};
    std::array<uint8_t, 16> _buttons{};
    double _across = 0; // how many of the driver's steps one of the mouse's makes
    double _down = 0;

    std::array<bool, 128> _isDown{}; // by scan code
    std::array<bool, kInputs> _isPressed{};
    double _movedAcross = 0; // in the driver's steps, not taken yet
    double _movedDown = 0;
};

} // namespace reluva::jedi
