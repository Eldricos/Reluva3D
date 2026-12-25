// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The keys that episodes 1 to 3 know, and what the launcher has for them.

#include "engines/keen/vorticons/console.h"

namespace reluva::keen::vorticons {

namespace {

constexpr const char *kContext = "game";

} // namespace

std::vector<ControlKey> controlKeys() {
    return {
        {{"up", "Up", kContext, {"key:UpArrow", "key:Keypad8", "pad:GamepadDpadUp", "axis:1-"}, false}},
        {{"down", "Down", kContext, {"key:DownArrow", "key:Keypad2", "pad:GamepadDpadDown", "axis:1+"}, false}},
        {{"left", "Left", kContext, {"key:LeftArrow", "key:Keypad4", "pad:GamepadDpadLeft", "axis:0-"}, false}},
        {{"right", "Right", kContext, {"key:RightArrow", "key:Keypad6", "pad:GamepadDpadRight", "axis:0+"}, false}},
        {{"up_left", "Up and Left", kContext, {"key:Home", "key:Keypad7"}, false}},
        {{"up_right", "Up and Right", kContext, {"key:PageUp", "key:Keypad9"}, false}},
        {{"down_left", "Down and Left", kContext, {"key:End", "key:Keypad1"}, false}},
        {{"down_right", "Down and Right", kContext, {"key:PageDown", "key:Keypad3"}, false}},
        {{"jump", "Jump", kContext, {"key:LeftCtrl", "key:RightCtrl", "pad:GamepadFaceDown"}, false}},
        {{"pogo", "Pogo Stick / Use Switch", kContext, {"key:LeftAlt", "key:RightAlt", "pad:GamepadFaceLeft"}, false}},
        // The game has no key for it: it's both of the above at once.
        {{"shoot", "Shoot (Jump and Pogo Together)", kContext, {"pad:GamepadFaceRight"}, false}},
        {{"status", "Status", kContext, {"key:Space", "pad:GamepadFaceUp"}, false}, scan::kSpace},
        {{"confirm", "Enter", kContext, {"key:Enter", "key:KeypadEnter", "pad:GamepadStart"}, false}, scan::kEnter},
        {{"menu", "Quit", kContext, {"key:Escape", "pad:GamepadBack"}, false}, scan::kEscape},
        {{"help", "Help", kContext, {"key:F1"}, false}, scan::kF1},
        {{"sound", "Sound On or Off", kContext, {"key:F2"}, false}, scan::kF2},
        {{"keyboard", "Keyboard", kContext, {"key:F3"}, false}, scan::kF3},
        {{"save", "Save (On the Map)", kContext, {"key:F5"}, false}, scan::kF5},
    };
}

} // namespace reluva::keen::vorticons
