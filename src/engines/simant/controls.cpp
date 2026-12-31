// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/controls.h"

namespace reluva::simant {

// Read from the program's accelerators and its keyboard routines (1:0de6, 1:0e8c, 1:8562, 1:3360).
const std::vector<x86::Win16Control> &controls() {
    using namespace keymod;
    static const std::vector<x86::Win16Control> kControls = {
        {"ant", "act", "Select or Move", {"mouse:left"}, 0, 0, 0},
        {"ant", "menu", "Ant Menu", {"mouse:right"}, 0, 0, 1},
        {"ant", "click_with_key", "Click with Keyboard", {"key:Space", "key:Insert"}, key::kSpace},
        {"ant", "pointer_left", "Pointer Left", {"key:LeftArrow"}, key::kLeft, 0, -1, true},
        {"ant", "pointer_right", "Pointer Right", {"key:RightArrow"}, key::kRight, 0, -1, true},
        {"ant", "pointer_up", "Pointer Up", {"key:UpArrow"}, key::kUp, 0, -1, true},
        {"ant", "pointer_down", "Pointer Down", {"key:DownArrow"}, key::kDown, 0, -1, true},
        {"ant", "center", "Center on Yellow Ant", {"key:Backspace"}, key::kBackspace},
        {"ant", "go_to", "Go to Yellow Ant", {"key:Shift+Backspace", "key:Home"}, key::kBackspace, kShift},
        {"ant", "recruit_5", "Recruit 5", {"key:1", "key:Keypad1"}, '1'},
        {"ant", "recruit_10", "Recruit 10", {"key:2", "key:Keypad2"}, '2'},
        {"ant", "recruit_all", "Recruit All", {"key:Ctrl+2", "key:Ctrl+Keypad2"}, '2', kCtrl},
        {"ant", "release_half", "Release Half", {"key:3", "key:Keypad3"}, '3'},
        {"ant", "release_all", "Release All", {"key:4", "key:Keypad4"}, '4'},
        {"ant", "exchange", "Exchange", {"key:X"}, 'x'},
        {"ant", "alarm", "Alarm Scent", {"key:0", "key:Keypad0"}, '0'},

        {"speed", "pause", "Pause Simulation", {"key:Shift+0"}, '0', kShift},
        {"speed", "slow", "Slow", {"key:Shift+1"}, '1', kShift},
        {"speed", "normal", "Normal", {"key:Shift+2"}, '2', kShift},
        {"speed", "fast", "Fast", {"key:Shift+3"}, '3', kShift},
        {"speed", "ultra", "Ultra", {"key:Shift+4"}, '4', kShift},

        {"view", "scroll_left", "Scroll Left", {"key:Ctrl+LeftArrow"}, key::kLeft, kCtrl, -1, true},
        {"view", "scroll_right", "Scroll Right", {"key:Ctrl+RightArrow"}, key::kRight, kCtrl, -1, true},
        {"view", "scroll_up", "Scroll Up", {"key:Ctrl+UpArrow"}, key::kUp, kCtrl, -1, true},
        {"view", "scroll_down", "Scroll Down", {"key:Ctrl+DownArrow"}, key::kDown, kCtrl, -1, true},
        {"view", "yard", "Yard", {"key:Ctrl+Y"}, 'y', kCtrl},
        {"view", "house", "House", {"key:Ctrl+5"}, '5', kCtrl},
        {"view", "strategic", "Strategic", {"key:Ctrl+6"}, '6', kCtrl},
        {"view", "graphic", "Graphic", {"key:Ctrl+7"}, '7', kCtrl},
        {"view", "surface", "Surface", {"key:Ctrl+8"}, '8', kCtrl},
        {"view", "black_nest", "Black Nest", {"key:Ctrl+9"}, '9', kCtrl},
        {"view", "red_nest", "Red Nest", {"key:Ctrl+0"}, '0', kCtrl},

        {"window", "edit", "Edit", {"key:Ctrl+E"}, 'e', kCtrl},
        {"window", "map", "Map", {"key:Ctrl+M"}, 'm', kCtrl},
        {"window", "behavior", "Behavior", {"key:Ctrl+B"}, 'b', kCtrl},
        {"window", "caste", "Caste", {"key:Ctrl+C"}, 'c', kCtrl},
        {"window", "history", "History", {"key:Ctrl+H"}, 'h', kCtrl},
        {"window", "info", "Info", {"key:Ctrl+I"}, 'i', kCtrl},
        {"window", "status", "Status", {"key:Ctrl+T"}, 't', kCtrl},
        {"window", "next", "Next Window", {"key:Ctrl+F6"}, key::kF1 + 5, kCtrl},
        {"window", "close", "Close Window", {"key:Ctrl+F4"}, key::kF1 + 3, kCtrl},
        {"window", "zoom", "Zoom Edit Window", {"key:Ctrl+Z"}, 'z', kCtrl},
        {"window", "move", "Move Window", {"key:Ctrl+P"}, 'p', kCtrl},

        {"game", "new", "New Game", {"key:Ctrl+N"}, 'n', kCtrl},
        {"game", "load", "Load Game", {"key:Ctrl+L"}, 'l', kCtrl},
        {"game", "save", "Save Game", {"key:Ctrl+S"}, 's', kCtrl},
        {"game", "save_as", "Save Game As", {"key:Ctrl+A"}, 'a', kCtrl},
        {"game", "quit", "Quit", {"key:Ctrl+Q"}, 'q', kCtrl},
        {"game", "autotrack", "AutoTrack", {"key:Ctrl+G"}, 'g', kCtrl},
        {"game", "music", "Music", {"key:Ctrl+J"}, 'j', kCtrl},
        {"game", "sound", "Sound Effects", {"key:Ctrl+K"}, 'k', kCtrl},

        {"help", "contents", "Help", {"key:F1"}, key::kF1},
        {"help", "pointer", "Help Pointer", {"key:Shift+F1", "key:Delete"}, key::kF1, kShift},
        {"help", "cancel_pointer", "Cancel Help Pointer", {"key:Escape"}, key::kEscape},
    };
    return kControls;
}

} // namespace reluva::simant
