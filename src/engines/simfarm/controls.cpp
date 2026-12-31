// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simfarm/controls.h"

namespace reluva::simfarm {

// Read from the program's accelerators and the Edit window's keyboard routine (5:3ce8).
const std::vector<x86::Win16Control> &controls() {
    using namespace keymod;
    static const std::vector<x86::Win16Control> kControls = {
        {"farm", "use", "Select or Use Tool", {"mouse:left"}, 0, 0, 0},
        {"farm", "look_inside", "Look Inside a Building", {"mouse:right"}, 0, 0, 1},

        {"airplane", "turn_left", "Turn Left", {"key:LeftArrow"}, key::kLeft, 0, -1, true},
        {"airplane", "turn_right", "Turn Right", {"key:RightArrow"}, key::kRight, 0, -1, true},
        {"airplane", "climb", "Climb", {"key:PageUp"}, key::kPageUp, 0, -1, true},
        {"airplane", "descend", "Descend", {"key:PageDown"}, key::kPageDown, 0, -1, true},
        {"airplane", "spray", "Start or Stop Spraying", {"key:Home"}, key::kHome},
        {"airplane", "land", "Land", {"key:End"}, key::kEnd},

        {"speed", "pause", "Pause Simulation", {"key:Ctrl+0"}, '0', kCtrl},
        {"speed", "slow", "Slow", {"key:Ctrl+1"}, '1', kCtrl},
        {"speed", "normal", "Normal", {"key:Ctrl+2"}, '2', kCtrl},
        {"speed", "fast", "Fast", {"key:Ctrl+3"}, '3', kCtrl},
        {"speed", "ultra", "Ultra", {"key:Ctrl+4"}, '4', kCtrl},

        {"window", "next", "Next Window", {"key:Ctrl+F6"}, key::kF1 + 5, kCtrl},
        {"window", "close", "Close Window", {"key:Ctrl+F4"}, key::kF1 + 3, kCtrl},

        {"game", "new", "New Game", {"key:Ctrl+N"}, 'n', kCtrl},
        {"game", "load", "Load Game", {"key:Ctrl+L"}, 'l', kCtrl},
        {"game", "load_crop", "Load Crop", {"key:Ctrl+C"}, 'c', kCtrl},
        {"game", "save", "Save Game", {"key:Ctrl+S"}, 's', kCtrl},
        {"game", "save_as", "Save Game As", {"key:Ctrl+A"}, 'a', kCtrl},
        {"game", "music", "Music", {"key:Ctrl+M"}, 'm', kCtrl},
        {"game", "sound", "Sound Effects", {"key:Ctrl+O"}, 'o', kCtrl},

        {"help", "contents", "Help", {"key:F1"}, key::kF1},
        {"help", "window", "Help on This Window", {"key:Alt+F1"}, key::kF1, kAlt},
    };
    return kControls;
}

} // namespace reluva::simfarm
