// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legoloco/host/controls.h"

#include "common/events.h"

namespace reluva::legoloco {

namespace {

constexpr const char *kContext = "game";

} // namespace

std::vector<input::Action> controlActions() {
    return {{"pointer_left", "Pointer Left", kContext, {"axis:0-", "pad:GamepadDpadLeft"}, true},
            {"pointer_right", "Pointer Right", kContext, {"axis:0+", "pad:GamepadDpadRight"}, true},
            {"pointer_up", "Pointer Up", kContext, {"axis:1-", "pad:GamepadDpadUp"}, true},
            {"pointer_down", "Pointer Down", kContext, {"axis:1+", "pad:GamepadDpadDown"}, true},
            {"left_click", "Left Mouse Button / Drag", kContext, {"mouse:left", "pad:GamepadFaceDown"}, false},
            {"right_click", "Right Mouse Button", kContext, {"mouse:right", "pad:GamepadFaceRight"}, false},
            // Opens the leave box, and in it stays (0x461f86, 0x437458).
            {"escape", "Leave Box / Stay", kContext, {"key:Escape", "pad:GamepadBack"}, false},
            // Opens the Toybox, and in the leave box leaves (0x461fb6, 0x437458).
            {"enter", "Toybox / Leave", kContext, {"key:Enter", "pad:GamepadStart"}, false},
            // The game's windowed mode, which is Reluva's window (0x461f22).
            {"windowed", "Windowed Mode", kContext, {"key:W", "pad:GamepadFaceUp"}, false}};
}

input::PointerLayout controlLayout() {
    return {controlActions(), {{"escape", key::kEscape}, {"enter", key::kReturn}, {"windowed", 'w'}}, true};
}

} // namespace reluva::legoloco
