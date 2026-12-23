// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include "common/pointer_input.h"

#include <map>
#include <string>
#include <vector>

namespace reluva::netimmerse {
// Map to the host's documented input interface, rather than guessing
// mission-specific commands or changing the original executable.
inline std::vector<input::Action> pointerActions() {
    return {{"pointer_left", "Pointer Left", "pointer", {"axis:0-"}, true},
            {"pointer_right", "Pointer Right", "pointer", {"axis:0+"}, true},
            {"pointer_up", "Pointer Up", "pointer", {"axis:1-"}, true},
            {"pointer_down", "Pointer Down", "pointer", {"axis:1+"}, true},
            {"left_click", "Left Mouse Button / Drag", "pointer", {"pad:GamepadFaceDown"}, false},
            {"right_click", "Right Mouse Button", "pointer", {"pad:GamepadFaceRight"}, false},
            {"middle_click", "Middle Mouse Button", "pointer", {}, false},
            {"wheel_up", "Mouse Wheel Up", "pointer", {"pad:GamepadDpadUp"}, false},
            {"wheel_down", "Mouse Wheel Down", "pointer", {"pad:GamepadDpadDown"}, false},
            {"enter", "Enter", "pointer", {"pad:GamepadStart"}, false},
            {"escape", "Escape", "pointer", {"pad:GamepadBack"}, false},
            {"space", "Space", "pointer", {"pad:GamepadFaceLeft"}, false}};
}

/** The pointer controls of LEGO Alpha Team: the mouse moved by how far, three keys. */
inline input::PointerLayout pointerLayout() {
    return {pointerActions(), {{"enter", key::kReturn}, {"escape", key::kEscape}, {"space", key::kSpace}}, false};
}

/** The shared pointer input, laid out as LEGO Alpha Team's. */
template<class Player>
class PointerInput : public input::PointerInput<Player> {
public:
    explicit PointerInput(const std::map<std::string, std::string> &settings)
        : input::PointerInput<Player>(pointerLayout(), settings) {}
};

} // namespace reluva::netimmerse
