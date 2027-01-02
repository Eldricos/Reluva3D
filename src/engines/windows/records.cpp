// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The releases the engine plays, each by its record
// (docs/engines/windows/records.md).

#include "engines/windows/records.h"

namespace reluva::windows {

namespace {

constexpr PartName kPartNames[] = {
    {"useHostThreads()", "kHostThreads", kHostThreads},
    {"useEraGdi()", "kEraGdi", kEraGdi},
    {"provideXpCalls()", "kXpCalls", kXpCalls},
    {"addMsvcr70()", "kMsvcr70", kMsvcr70},
    {"addMsvcr71()", "kMsvcr71", kMsvcr71},
    {"loadMsvcp60()", "kMsvcp60", kMsvcp60},
    {"Machine::directX8", "kDirectX8", kDirectX8},
    {"Machine::a3d", "kA3d", kA3d},
    {"Machine::directMusicMixer", "kDirectMusic", kDirectMusic},
    {"Machine::directShowMixer", "kDirectShow", kDirectShow},
    {"DirectX::offerPalettized()", "kPalettized", kPalettized},
    {"addMsvcr80()", "kMsvcr80", kMsvcr80},
    {"useUnicodeWindows()", "kUnicodeWindows", kUnicodeWindows},
    {"raiseFaults()", "kRaiseFaults", kRaiseFaults},
    {"LocalSockets", "kLocalNetwork", kLocalNetwork},
    {"useFineCounter()", "kFineCounter", kFineCounter},
    {"Machine::voodooOpenGl", "kVoodooOpenGl", kVoodooOpenGl},
    {"loadMsvcp71()", "kMsvcp71", kMsvcp71},
};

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

GameRecord unrealTournament2003Demo() {
    GameRecord r;
    r.gameId = "ut2003demo";
    r.name = "Unreal Tournament 2003 Demo";
    r.release = "Demo build 2206";
    r.language = "en";
    // Its program, the two libraries everything else stands on, and its
    // first map, as the demo's installer leaves them.
    r.files = {{"System/UT2003.exe", "f22002663a0eafa693a35f9b5144e4aa", 172032},
               {"System/Core.dll", "6ea6e630e202677ce08ba231ffe3f8b9", 643072},
               {"System/Engine.dll", "2fc162846c0058eb93784804b8d45bf5", 3518464},
               {"Maps/DM-Antalus.ut2", "bb6fd52f7d771596e75376a763c8ce0e", 3818499}};
    r.program = "System\\UT2003.exe";
    r.driveLabel = "UT2003DEMO";
    // As windows-needs finds: threads, the XP era's calls (the UTF-16
    // forms throughout), MSVCR70, and DirectX 8's Direct3D, DirectInput and
    // DirectSound, which D3DDrv.dll and ALAudio.dll are loaded to use.
    r.parts = kHostThreads | kEraGdi | kXpCalls | kMsvcr70 | kDirectX8;
    r.windowsVersion = "xp";
    // Engine.dll has SSE throughout: its readme's least is a Pentium III or
    // an Athlon (Help/ReadMe-Demo.int.txt, 1.1).
    r.cpu = "pentium-iii";
    // Its packages are mapped whole: at 64 MB there's no room for the
    // program, and its libraries need more natives than the usual room.
    r.memoryMb = 512;
    r.natives = x86::Cpu::kMostNatives;
    r.replacedFunctions = {{"UT2003.exe", 0x37f0, 0x200, "7bc2c4b80728d91efefdde3aac93e18c", "memcpy-forward"}};
    r.icons = {"Help/Unreal.ico", "System/UT2003.exe"};
    r.documents = {{"Help/ReadMe-Demo.int.txt", "Read Me", ""}};
    // Its Settings menu sets its own keys, kept in System/User.ini.
    r.nativeControls = NativeControls::kLimited;
    r.nativeControlsNotice = "The demo's Settings menu sets its own keys and mouse, kept with its saves; "
                             "Reluva's bindings aren't passed to it.";
    r.resumeRestriction = "The demo keeps no saved games: each match starts from its menus.";
    r.pauseRestriction = "Pausing with Pause/Break hasn't been checked with the demo; Escape opens its own menu.";
    r.fpsRestriction = "The demo sets its own pace; Reluva shows at most 60 of its frames a second.";
    return r;
}

GameRecord quake2Test() {
    GameRecord r;
    r.gameId = "quake2test";
    r.name = "Quake II Test";
    r.release = "Test 3.00";
    r.language = "en";
    // Its program, its software renderer, its game's library and its pak,
    // as the test's archive has them.
    r.files = {{"q2test.exe", "dd698517a9cd69aaca14d5ff1938be5a", 293888},
               {"ref_soft.dll", "7b46cf6383f65ec899f9ca547c21a425", 206336},
               {"gamex86.dll", "c6b0a427ad49f1ac2768c9993e943c93", 347648},
               {"baseq2/pak0.pak", "77d75dc69b4e5656e834c819d7c217b0", 23917145}};
    r.program = "q2test.exe";
    r.driveLabel = "Q2TEST";
    // As windows-needs finds: the later calls, and Winsock, which must
    // start (0x4195d4), or the program stops in its shutdown, called before
    // its player was set up. Its frames' time comes from the performance
    // counter (0x41b3e3): in whole milliseconds, most of its frames take
    // none, and its loading times out.
    // Its OpenGL renderer on 3dfx's MiniGL (gl_driver 3dfxgl) gets Reluva's
    // MiniGL and a Voodoo, whose Glide needs more natives than the usual room.
    r.parts = kXpCalls | kLocalNetwork | kFineCounter | kVoodooOpenGl;
    r.natives = x86::Cpu::kMostNatives;
    r.windowsVersion = "95";
    // Its renderer reserves 2 MB for each model it loads (0x10002cb0): at
    // 128 MB a map's models run out of room.
    r.memoryMb = 256;
    r.icons = {"q2test.exe"};
    r.documents = {{"readme.txt", "Read Me", ""}};
    // Its Key Config menu (F4) binds its keys, kept in baseq2/config.cfg.
    r.nativeControls = NativeControls::kLimited;
    r.nativeControlsNotice = "The test's Key Config menu (F4) sets its own keys and mouse, kept with its saves; "
                             "Reluva's bindings aren't passed to it.";
    r.resumeRestriction = "The test saves and loads its own games, from its Save Game (F2) and Load Game (F3) "
                          "menus; Reluva doesn't start one for it.";
    r.pauseRestriction = "Pausing with Pause/Break hasn't been checked with the test; Escape opens its own menu.";
    r.fpsRestriction = "The test sets its own pace; Reluva shows at most 60 of its frames a second.";
    return r;
}

} // namespace

std::span<const PartName> partNames() {
    return kPartNames;
}

uint32_t partNamed(std::string_view scan) {
    for (const PartName &p : kPartNames)
        if (scan == p.scan)
            return p.part;
    return 0;
}

const std::vector<GameRecord> &gameRecords() {
    static const std::vector<GameRecord> kRecords = {flightUnlimitedDemo(), unrealTournament2003Demo(), quake2Test()};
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
