// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// A step of a mission's briefing as the executable's table gives it
// (docs/engines/newworlds/systems/briefings.md#briefings): it lasts the longer of its minimum and its clip.
struct BriefingRow {
    const char *mission;
    char side;        // 'F', 'K', 'R'
    int minimum;      // script seconds (kScriptSecond)
    const char *clip; // the voice clip's stem ("F1005"; "" silent)
    uint32_t page;    // the string shown (0 none)
    int view;         // 0 relief, 1 ground, 2 model, 3 galaxy, 4 star system, 5 emblem
    // where a map view looks (map position; -1 the whole map)
    int a;
    int b;
    int type;          // a model view's object type (0 unknown)
    bool hold;         // waits for the mission script's show (a scene played out)
    int scene;         // the briefing scene's unit it follows (briefingScene; -1 none)
    int scheme;        // the Tricorder's and relief's drawing (0 ring hatch, 1 dot, 2 grid lines)
    int zoom;          // the Tricorder's zoom (0 X4, 1 X2, 2 X1)
    int tricorderView; // the Tricorder's view (0 Starship, 1 Relief, 2 Relief orbit, 3 Relief fixed)
    // Where its boxes go (docs/engines/newworlds/formats/exe-tables.md#levels): the text's and the scene
    // dialog's, each one of the game's 7 dialog slots (0 none; briefing.h).
    int textSlot;
    int sceneSlot;
    // A model view drawn solid: exe view 4 naming a single object (CD1's
    // power station), not the ghost-lit view 2.
    bool solid = false;
};

// A step's camera, as its record has it: the mode (0x5d1f38's table: 1 the
// orbit round the object, 2 not traced, 11 and 12 the star system's and
// galaxy's, 13 over the object's shoulder towards the second), the lag flag
// (1 the eye and view eased into place, 2 set outright), the distance code
// (1 2000, 2 800, 3 the camera's own: 0x5d2230), and the selection sets the
// objects are the first members of ("" none).
struct BriefingCamera {
    int mode;
    int lag;
    int distance;
    const char *object;
    const char *toward;
};
const BriefingCamera &briefingCamera(const BriefingRow &row);

// A briefing scene's unit: what the mission's briefing script flies over
// the map while the briefing plays (F1's shuttle): its type, where it
// starts (map position), its height, and the waypoints it flies to.
struct BriefingScene {
    int type;
    int a;
    int b;
    float height;
    int ways;
    int way[8][2];
};
const BriefingScene *briefingScene(int index);

// A mission's steps for a side, in order (empty if the table has none).
std::vector<const BriefingRow *> briefingRows(std::string_view mission, char side);

// The officer number a section's messages carry in a mission ("science",
// "intelligence", ...; 0 none known): their face is the large portrait
// at that number less one in the race's list (docs/engines/newworlds/systems/tricorder.md#the-tricorder).
struct MessageFace {
    const char *mission;
    char side;
    const char *section;
    int number;
};
int messageOfficer(std::string_view mission, char side, std::string_view section);

} // namespace reluva::newworlds
