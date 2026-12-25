// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/title_look.h"

namespace reluva::paganitzu {

namespace {

TitleLook makeLook1() {
    constexpr Point kNameAt(20, 60);
    constexpr Point kStarAt(290, 36);
    TitleLook look;
    // The picture's left and top edges are off the page the text is written on, and so black from then on.
    look.story = {{"P1_BACKE.PCC", {5, 5}, {5, 5, 320, 200}, {0, 0, 320, 192}, {0, 5}, {228, 236, 245, 254, 263, 274}}};
    look.title = "P1_TITEG.PCC";
    look.makers = 285;
    // 0x3220
    look.gleam = {{"P1_ROSE2.PCC", kNameAt}, {"P1_ROSE3.PCC", kNameAt}, {"P1_ROSE4.PCC", kNameAt},
                  {"P1_ROSE1.PCC", kNameAt}, {"P1SPARK1.PCC", kStarAt}, {"P1SPARK2.PCC", kStarAt},
                  {"P1SPARK3.PCC", kStarAt}, {"P1SPARK2.PCC", kStarAt}, {"P1SPARK1.PCC", kStarAt}};
    look.gleamRests = true;
    look.besideText = "P1ALSPIE.PCC";
    look.besideTextAt = {197, 5};
    look.besideTextMovesTo = 197;
    look.about = {303, 320};
    look.newScore = 408;
    look.nameBox = {11, 146, 151, 165};
    look.nameBoxEdges = {ega::kBlue, ega::kLightBlue};
    look.cheats = 339;
    look.order = {{{396, 389}, false}, {{358}, false}, {{380}, true}};
    look.pressAKey = 407;
    return look;
}

/** From paga2.001: the story's 0x0b01, the gleam 0x3142, the dagger 0x31c0, and the pages 0x25d9 and 0x2660. */
TitleLook makeLook2() {
    constexpr Point kNameAt(32, 39);
    constexpr Rect kAll(0, 0, 320, 200);
    constexpr Rect kOverCave(48, 30, 288, 174);
    constexpr Rect kLeftOfAl(0, 20, 169, 161);
    constexpr Rect kRightOfAl(140, 30, 317, 161);
    TitleLook look;
    look.story = {{"P2IMAGE3.PCC", {}, kAll, kOverCave, {kOverCave.left, kOverCave.top}, {1, 9}},
                  {"P2ALFALE.PCC", {}, kAll, kLeftOfAl, {kLeftOfAl.left, kLeftOfAl.top}, {17, 28}},
                  {"P2DOORE.PCC", {}, kAll, kRightOfAl, {kRightOfAl.left, kRightOfAl.top}, {40, 53, 63}}};
    look.title = "P2TITLE.PCC";
    look.makers = 67;
    look.gleam = {
        {"P2SHIN1.PCC", kNameAt}, {"P2SHIN2.PCC", kNameAt}, {"P2SHIN3.PCC", kNameAt}, {"P2SHIN4.PCC", kNameAt}};
    look.gleamRests = false;
    look.besideText = "P2_DAG3E.PCC";
    look.besideTextAt = {112, 10};
    look.besideTextMovesTo = 200;
    look.about = {85, 102};
    look.newScore = 121;
    look.nameBox = {11, 146, 151, 165};
    look.nameBoxEdges = {ega::kRed, ega::kLightRed};
    look.cheats = 132;
    look.order = {{{151}, false}, {{173}, true}};
    look.pressAKey = 200;
    return look;
}

/** From paga3.001: the story's 0x0a9b, the letters' 0x13f0 and 0x33c1, the skull 0x37d9, and the pages 0x27b7 and 0x283e. */
TitleLook makeLook3() {
    constexpr Rect kAll(0, 0, 320, 200);
    constexpr Rect kOverSkull(0, 34, 320, 87);
    constexpr Rect kUnderDagger(0, 150, 320, 200);
    constexpr Rect kOverAl(45, 14, 301, 61);
    constexpr Rect kInWall(152, 33, 316, 142);
    TitleLook look;
    look.story = {{"SKULLE.PCC", {}, kAll, kOverSkull, {kOverSkull.left, kOverSkull.top}, {1, 7, 12}},
                  {"OMIALDAG.PCX", {}, kAll, kUnderDagger, {kUnderDagger.left, kUnderDagger.top}, {16}},
                  {"ALDEAD.PCC", {}, kAll, kOverAl, {kOverAl.left, kOverAl.top}, {19, 23}},
                  {"GUTS1E.PCC", {}, kAll, kInWall, {kInWall.left, kInWall.top}, {28, 39, 49}}};
    look.title = "P3TITE.PCC";
    look.makers = 56;
    look.gleamRests = false;
    look.letterPictures = "P3TITANI.PCC";
    look.letters = {
        {{9, 5}, {34, 52}}, {{45, 3}, {200, 16}}, {{79, 4}, {105, 61}}, {{121, 3}, {226, 65}}, {{156, 6}, {270, 93}}};
    look.besideText = "OMISKULL.PCC";
    look.besideTextAt = {205, 5};
    look.besideTextMovesTo = 205;
    look.about = {74, 91};
    look.newScore = 179;
    look.nameBox = {8, 146, 151, 165};
    look.nameBoxEdges = {ega::kMagenta, ega::kLightMagenta};
    look.cheats = 110;
    look.order = {{{129}, false}, {{151}, true}};
    look.pressAKey = 178;
    return look;
}

} // namespace

const TitleLook &titleLook(int part) {
    static const TitleLook kLook1 = makeLook1();
    static const TitleLook kLook2 = makeLook2();
    static const TitleLook kLook3 = makeLook3();
    return part == 1 ? kLook1 : part == 2 ? kLook2 : kLook3;
}

} // namespace reluva::paganitzu
