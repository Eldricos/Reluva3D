// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The releases the engine plays, each by its record
// (docs/engines/windows/records.md).

#include "engines/windows/records.h"

namespace reluva::windows {

namespace {

GameRecord flightUnlimitedDemo() {
    GameRecord r;
    r.gameId = "flightunlimiteddemo";
    r.name = "Flight Unlimited Demo";
    r.release = "Windows 95 demo";
    r.language = "en";
    // Its program, and a file of each of its two piles (the lessons' and
    // the game's), as the demo's installer leaves them.
    r.files = {{"FLIGHT.EXE", "f2ae3087cdd01c76c5433c5e8fc54101", 2105386},
               {"GENPILE/DEMO.RES", "227e72bd2aa19e8a0fba1ce42ca37d18", 400838},
               {"ENGPILE/STRINGS.RES", "0464212366dfd8d9a31630e27fa558d2", 318462}};
    r.program = "FLIGHT.EXE";
    r.driveLabel = "FLIGHT";
    // As windows-needs finds: threads (CreateThread, TlsAlloc), its
    // palette's calls (SetSystemPaletteUse) and its settings' file
    // (GetPrivateProfileIntA).
    // Its pictures are of 8-bit colour: offered 16-bit modes alone, it
    // takes one and draws its 8-bit pixels into it.
    r.parts = kHostThreads | kEraGdi | kXpCalls | kPalettized;
    // A Windows 95 program of 1996: it's told it runs there.
    r.windowsVersion = "95";
    // Its exit function (0x5051c2) runs its list of what to do at exit
    // (0x4d3d8f) through this call. The list's last (0x41056c) shows the
    // two screens of the full game's, then empties the window's messages
    // with a WM_QUIT of its own (0x4d29f4), whose message loop (0x4d28c0)
    // calls exit again on finding it: the list, run again, calls through
    // its empty entries.
    r.exitListCall = 0x5051c5;
    r.icons = {"FLIGHT.EXE"};
    r.documents = {{"README.TXT", "Read Me", ""}};
    // Its keys are fixed (README.TXT's "Flying with the keyboard"); its
    // joystick is calibrated in its own menu.
    r.nativeControls = NativeControls::kLauncherOnly;
    r.resumeRestriction = "The demo keeps no saved games: each flight starts from the airfield's office.";
    r.pauseRestriction = "Pausing with Pause/Break hasn't been checked with the demo; it pauses when its window "
                         "loses focus.";
    r.fpsRestriction = "The demo sets its own pace; Reluva shows at most 60 of its frames a second.";
    return r;
}

} // namespace

const std::vector<GameRecord> &gameRecords() {
    static const std::vector<GameRecord> kRecords = {flightUnlimitedDemo()};
    return kRecords;
}

std::vector<GameVariant> detectionTable() {
    std::vector<GameVariant> table;
    for (const GameRecord &r : gameRecords())
        table.push_back({r.gameId, r.name + " (" + r.release + ")", r.language, "windows", r.files});
    return table;
}

const GameRecord *findRecord(const std::string &gameId, const std::filesystem::path &dir) {
    for (const GameRecord &r : gameRecords())
        if (r.gameId == gameId &&
            !detectFromTable("windows", {{r.gameId, r.name, r.language, "windows", r.files}}, dir).empty())
            return &r;
    return nullptr;
}

} // namespace reluva::windows
