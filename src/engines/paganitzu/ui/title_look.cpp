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
    look.cheats = 132;
    look.order = {{{151}, false}, {{173}, true}};
    look.pressAKey = 200;
    return look;
}

} // namespace

const TitleLook &titleLook(int part) {
    static const TitleLook kLook1 = makeLook1();
    static const TitleLook kLook2 = makeLook2();
    return part == 1 ? kLook1 : kLook2;
}

} // namespace reluva::paganitzu
