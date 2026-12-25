// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The keys that episodes 4 and 5 know, and what the launcher has for them.

#include "engines/keen/galaxy/console.h"

namespace reluva::keen::galaxy {

namespace {

constexpr const char *kContext = "game";

} // namespace

std::vector<ControlKey> controlKeys() {
    return {
        {{"up", "Up", kContext, {"key:UpArrow", "key:Keypad8", "pad:GamepadDpadUp", "axis:1-"}, false}, scan::kUp},
        {{"down", "Down", kContext, {"key:DownArrow", "key:Keypad2", "pad:GamepadDpadDown", "axis:1+"}, false},
         scan::kDown},
        {{"left", "Left", kContext, {"key:LeftArrow", "key:Keypad4", "pad:GamepadDpadLeft", "axis:0-"}, false},
         scan::kLeft},
        {{"right", "Right", kContext, {"key:RightArrow", "key:Keypad6", "pad:GamepadDpadRight", "axis:0+"}, false},
         scan::kRight},
        {{"up_left", "Up and Left", kContext, {"key:Home", "key:Keypad7"}, false}, scan::kHome},
        {{"up_right", "Up and Right", kContext, {"key:PageUp", "key:Keypad9"}, false}, scan::kPageUp},
        {{"down_left", "Down and Left", kContext, {"key:End", "key:Keypad1"}, false}, scan::kEnd},
        {{"down_right", "Down and Right", kContext, {"key:PageDown", "key:Keypad3"}, false}, scan::kPageDown},
        {{"jump", "Jump", kContext, {"key:LeftCtrl", "key:RightCtrl", "pad:GamepadFaceDown"}, false}, scan::kCtrl},
        {{"pogo", "Pogo Stick", kContext, {"key:LeftAlt", "key:RightAlt", "pad:GamepadFaceLeft"}, false}, scan::kAlt},
        {{"shoot", "Shoot", kContext, {"key:Space", "pad:GamepadFaceRight"}, false}, scan::kSpace},
        {{"status", "Status, or Yes", kContext, {"key:Enter", "key:KeypadEnter", "pad:GamepadFaceUp"}, false},
         scan::kEnter},
        {{"menu", "Control Panel", kContext, {"key:Escape", "pad:GamepadStart"}, false}, scan::kEscape},
        {{"help", "Help", kContext, {"key:F1", "pad:GamepadBack"}, false}, scan::kF1},
    };
}

} // namespace reluva::keen::galaxy
