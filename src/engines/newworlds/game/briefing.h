// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/formats/string_table.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::newworlds {

// What a briefing step shows behind its page (see
// docs/engines/newworlds/research/play.md).
enum class BriefingView {
    kGalaxy,     // the Tabula Rasa galaxy
    kStarSystem, // the mission's star system
    kGround,     // the map, from the ground
    kRelief,     // the map as the relief grid
    kModel,      // a building or ship turning on a grid
    kEmblem,     // the side's emblem
};

// One step of a mission's briefing: a voice clip (its stem, e.g. "K1005";
// empty for a silent step), the string table's page shown (its id; 0 for
// none) and the view behind it.
struct BriefingStep {
    // Its camera, from its record (briefing_data.h's BriefingCamera): the
    // mode (13: over the object's shoulder towards the second), the lag
    // flag (1: the eye and view eased into place, 0x5d4ce2, 0x514eb0; 2 put
    // there outright), the distance code (1 2000, 2 800, 3 the camera's
    // own) and the selection sets naming its objects.
    int cameraMode = 1;
    int lag = 2;
    int distance = 3;
    std::string objectSet;
    std::string towardSet;
    // Mode 13's objects' map positions where their sets aren't in Reluva's
    // starting world (-1: none): F1's Taubat colonies.
    int shoulderA = -1;
    int shoulderB = -1;
    int towardA = -1;
    int towardB = -1;
    std::string clip;
    uint32_t page = 0;
    BriefingView view = BriefingView::kEmblem;
    // For a map view, the place it looks at: a map position as the game
    // gives them (eighths of a block, row first), or -1 for the whole map.
    int siteA = -1;
    int siteB = -1;
    // For a model view, the model shown ("geo/bad/tt.geo"); empty if unknown.
    std::string model;
    // Its race ('F', 'K', 'R'; anything else for the natives and the rest):
    // the game lights it in that race's colour (briefingModelLight).
    char modelRace = 0;
    // How long it lasts at least, in seconds (it lasts the longer of this
    // and its clip).
    double minimum = 0;
    // The briefing scene's unit the camera follows (briefingScene; -1 none).
    int scene = -1;
    // How the Tricorder and the relief view draw the ground meanwhile (0
    // the ring hatch, 1 the dot, 2 grid lines; docs/engines/newworlds/systems/tricorder.md#the-tricorder).
    int scheme = 0;
    // The Tricorder's zoom (0 X4, 1 X2, 2 X1) and view (0 Starship, 1
    // Relief, 2 Relief orbit, 3 Relief fixed) the step sets.
    int zoom = 1;
    int tricorderView = 1;
    // When it ends the game tells the level's script (it mails
    // "<Fed|Kli|Rom>_scene_NN_clear") and waits for the script to show a
    // scene. Every release script that listens starts the briefing's
    // shuttle on its path and shows the next scene at once, so the step
    // after it plays with the shuttle setting off (docs/engines/newworlds/formats/exe-tables.md#levels).
    bool hold = false;
    bool solid = false; // a model view drawn solid (BriefingRow::solid)
    // Its boxes' dialog slots (0 none): the page's and the scene dialog's.
    // The game has 7, each 184 x 144 on a 640 x 480 screen
    // (docs/engines/newworlds/formats/exe-tables.md#global-tables); briefingSlot() gives one.
    int textSlot = 1;
    int sceneSlot = 0;
};

// The light a briefing's model view shows a model under (STNW.exe's
// briefing, 0x4d8816-0x4d8870; no ambient light): by the model's own
// race, not the side being briefed.
Color briefingModelLight(char race);

// A briefing dialog slot's box on a 640 x 480 screen (x, y, w, h); false
// for slot 0 (none) or one out of range.
bool briefingSlot(int slot, int &x, int &y, int &w, int &h);

// The briefing of a mission played as a side ('F', 'K', 'R'): the
// executable's own step table (briefing_data.h; every mission has one);
// for one without, built by the rule the recordings showed: the clips in
// number order, one per step, given to the table's heading pages in order
// (leaving out the transmission, pass and fail pages and empty ones), the
// first over the galaxy, the second over the star system, the rest over
// the map; clips left over play over the emblem.
// clips: the mission's voice clips (stems), sorted.
std::vector<BriefingStep> briefingScript(std::string_view shortName, char side, const StringTable &table,
                                         const std::vector<std::string> &clips);

// Whether the executable has a mission's briefing table.
bool hasRecordedBriefing(std::string_view shortName, char side);

// The order clips play in: by number, a lettered clip right after its
// number (K12009 before K12009A before K12010).
bool clipBefore(const std::string &a, const std::string &b);

} // namespace reluva::newworlds
