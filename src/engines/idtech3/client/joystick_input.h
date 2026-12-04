// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/cvars.h"

#include "common/events.h"
#include "common/input_actions.h"

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace reluva::idtech3 {

/**
 * The joystick as Elite Force's engines read it once a frame (both
 * stvoy.exe and stvoyHM.exe; see docs/engines/idtech3/games/stvef/systems/input.md):
 * its buttons as the keys JOY1 to JOY32; its x and y axes either analog
 * (joy_xbutton, joy_ybutton 0), turning and moving the player through
 * PlayerInput, or, like its third and fourth axes, a key for each way past
 * joy_threshold (x: the arrow keys left and right, y: up and down; the
 * others JOY16 to JOY19); the hat's four ways JOY24 to JOY27. Nothing
 * while in_joystick is 0, as the original.
 */
class JoystickInput {
public:
    /**
     * Creates the original's settings (in_joystick, joy_threshold,
     * joy_xbutton, joy_ybutton) at its defaults.
     */
    static void registerCvars(CvarStore &cvars);

    /** A joystick event from the system (the rest are ignored). */
    void event(const Event &ev);

    /**
     * A frame's reading: the keys that went down or up since the last
     * (Quake III key numbers), and the analog axes, -127 to 127 (x right
     * and y forward negative, as the original's), 0 when not analog.
     */
    struct Frame {
        std::vector<std::pair<int32_t, bool>> keys;
        int32_t x = 0;
        int32_t y = 0;
    };
    /** Require neutral controls before emitting input in a new context. */
    void rearm() { _armed = false; ++_contextGeneration; }
    /** Changes even if a callback leaves and re-enters the same context. */
    uint64_t contextGeneration() const { return _contextGeneration; }
    template <class Dispatch>
    void dispatchFrame(const Frame &frame, Dispatch dispatch) {
        const auto generation = _contextGeneration;
        for (size_t i = 0; i < frame.keys.size(); ++i) {
            const auto [key, down] = frame.keys[i];
            if (!dispatch(key, down) || generation != _contextGeneration) {
                // The frame already advanced its sampled state. Roll back
                // undispatched changes so the next frame cannot release a
                // key whose press never reached the game.
                for (size_t k = i + 1; k < frame.keys.size(); ++k)
                    rollbackKey(frame.keys[k].first, frame.keys[k].second);
                break;
            }
        }
    }

    /** This frame's reading, at the settings in `cvars`. */
    Frame frame(const CvarStore &cvars, const std::vector<std::string> &reserved = {},
                const input::BindingAliases &aliases = {});

private:
    // JOY1 to JOY32 held
    bool _armed = true;
    uint64_t _contextGeneration = 0;
    uint32_t _buttons = 0;
    uint32_t _lastButtons = 0;
    std::array<int32_t, 4> _axes{}; // -32768 to 32767
    uint8_t _hat = 0;
    void rollbackKey(int32_t key, bool down);
    uint32_t _lastWays = 0; // the axes' and hat's keys held (the original's bits)
};

} // namespace reluva::idtech3
