// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/euts/euts.h"

#include "engines/awe/euts/script.h"

namespace reluva::awe::euts {

const GameInfo &game() {
    static const GameInfo kGame{
        .id = "euts",
        // interface.txt's "title" row, read by 0x4017c0 for WinMain's
        // CreateWindowExW (0x401a13), as Orient Express's.
        .title = "Agatha Christie - Evil Under the Sun",
        .titleFromInterface = true,
        // Built with `reluva --hash`: the executable and the item list.
        .variants = {{"euts",
                      "Agatha Christie: Evil Under the Sun",
                      "en",
                      "windows",
                      {{"euts.exe", "a4ac241b22912d9c98a466f5d80527a6", 679936},
                       {"Text/itemlist.txt", "b4285812e7bd55092ef241dd1c6eba7e", 17516}}},
                     // Its patch 1 (January 2008): the executable alone,
                     // rebuilt (systems/releases.md).
                     {"euts",
                      "Agatha Christie: Evil Under the Sun, patch 1",
                      "en",
                      "windows",
                      {{"euts.exe", "e45f63f5d09193f20c65e6cfb3277278", 667648},
                       {"Text/itemlist.txt", "b4285812e7bd55092ef241dd1c6eba7e", 17516}}}},
        .fallback = {{"euts",
                      "Agatha Christie: Evil Under the Sun (unknown release)",
                      "",
                      "windows",
                      {{"euts.exe", "", -1}, {"Text/itemlist.txt", "", -1}, {"granny2.dll", "", -1}}}},
        .playable = true, // played from a new game to the credits (TESTING.md)
        // Setup's typical install, as the other two games': the game, and
        // euts.exe, readme.txt and ac.ico beside it (disc 1's data1.hdr).
        .setupGroups = {"Program Executable Files", "Txt Files"},
        // Its window's client area (0x401a13: 0x400 by 0x300).
        .width = 1024,
        .height = 768,
        .condition = condition,
        .verb = verb,
        .ringBox = true,
        .granny = GrannyVersion::k27,
        .animationDigits = 2,
        .animOptions = true,
        // The gestures out over 0.25 s (0x404ae0), a talking idle over its
        // own ease (0x404588).
        .gestureEase = 0.25f,
        .talkIdleEase = -1,
        // 15 animations at once (0x404ae0's), its layers laid on by their
        // weights' sum (0x429b04).
        .animationSlots = 15,
        .summedLayers = true,
        // Its tables have no Act column, and name their recordings
        // (0x43a3d0); loaded by 0x419d00, an act's by 0x423e78 (whose
        // com_act%02d.txt no release has).
        .dialogue = {.actColumn = false,
                     .voiceColumns = true,
                     .always = {"text/dialogue/gen_poirot.txt", "text/dialogue/gen_comments.txt",
                                "text/dialogue/gen_characters.txt"},
                     .acts = "text/dialogue/act",
                     .actsByNumber = true,
                     .folders = {},
                     .characters = nullptr,
                     .places = nullptr,
                     .events = {"text/dialogue/events/"}},
        // The rest as Orient Express's, to be compared in phase 3
        // (docs/engines/awe/games/euts/PLAN.md).
        // Its dialogue manager (0x43b6f0 on): Poirot and Hastings both
        // players; the finale act 8's solving talks.
        .talk = {.player = "poirot",
                 .partner = "hastings",
                 .playerColour = 6,
                 .partnerColour = 8,
                 .playersContained = true,
                 .playerKeepsColour = true,
                 .finale = "act 8",
                 .finaleExit = "gen_sumexit",
                 .finaleParts = {"movsolves", "8hpdr", "8ahdr"},
                 .exitKept = true,
                 .greetFirst = true,
                 .alternativeOnce = true,
                 .advanceOpen = true,
                 .interrupt = true,
                 .skipWhileWalking = false,
                 .finaleBox = 0,
                 .speakerElse = {}},
        // Its night: evening outdoors alone, lit by its night lights
        // (0x402790, 0x421ce0).
        .lighting = {.lateNight = false, .nightLights = true},
        .fonts = {},
        .dialogueBox = {.columns = true},
        // Its scenes and saves end .ac3 (Saved.Games\slot%d.ac3,
        // saved.games\quick.ac3, locations\%s\*.ac3); the saves'
        // records Orient Express's but ACTI (0x413d80).
        .saves = {.layout = {.longAct = true}, .extension = ".ac3", .screen = {}, .last = nullptr},
        // Its acts by number alone; each over once its conditions hold,
        // and act 4's one step: tag act4b once three talks and two tags
        // are done (0x40a89a).
        .flow = {.scenes = ".ac3",
                 .actLetters = false,
                 .visitsByPart = true,
                 .keepsShownPlaces = true,
                 .actForgetsReturn = true,
                 .countedCompletion = true,
                 .actStep = "act 4, !tag act4b, talk 4lmrl f, talk 4crhl b, talk 4asbb b, tag barryenginedone, "
                            "tag chemistryset",
                 .actStepRun = "tag act4b",
                 // Play ("act"); its "playover"s are the debug buttons.
                 .lettersWithoutCtrl = true,
                 .lastSceneTag = true,
                 .newGame = "playgameover",
                 .loadingByAct = "interface/loading/loading_act%d.jpg"},
        // The options screen (0x42d900, draw 0x42db70): its labels in the
        // background picture; the ticks at fixed places.
        .options = {.thumbLeft = 692,
                    .font = "font 7",
                    .boxLabels = 938,
                    .boxRows = {386, 446, 506, 566, 626, 686},
                    .labels = false,
                    .thumb = "slider.png",
                    .tick = "check.jpg",
                    .freezeB68 = true},
        .yesNo = {},
        // Its developers' mode, the lists one at a time (0x417be0).
        .developer = {.code = "semagewa", .build = "9.24.07 - Beta 5 Build", .fpsCentred = false, .oneList = true},
        // No passports or fingerprint cards; its four windows.
        // The item in hand's picture 31 in (0x4184c7).
        .inventory = {.cards = false, .cursorAt = {31, 31}, .itemColumns = {5, 3, 6}, .windows = true},
        .safe = {},
        .dropDown = true,
        .sideCursors = true,
        .stopwatch = stopwatch,
        .exe = "euts.exe",
        // Its binkw32.dll is 1.8s (0x1801d000).
        .movieColours = bink::Movie::Rgb::kBinkw18,
        // Orient Express's path-finder: its functions found by their first
        // bytes, the object made the same size (0x402577).
        .pathFinder = {.statics = {0x430240, {0xdd, 0x05, 0x88, 0x3d, 0x48, 0x00, 0xdc, 0x25}},
                       .constructor = {0x430260, {0x8b, 0xc1, 0xb1, 0xff, 0xc7, 0x00, 0x90, 0x3d}},
                       .buildTables = {0x430320, {0x56, 0x8b, 0xf1, 0x57, 0xb9, 0x00, 0x04, 0x00}},
                       .search = {0x430960, {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8, 0x83, 0xec}},
                       .operatorNew = {0x473691, {0x6a, 0x01, 0xff, 0x74, 0x24, 0x08, 0xe8, 0x73}},
                       .operatorDelete = {0x473412, {0xff, 0x74, 0x24, 0x04, 0xe8, 0x79, 0x12, 0x00}},
                       .objectSize = 0x4d4600},
    };
    return kGame;
}

} // namespace reluva::awe::euts
