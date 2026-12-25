// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part3/cga_ending.h"

#include "engines/paganitzu/ui/boxes.h"

namespace reluva::paganitzu::part3 {

void CgaEnding::play() {
    tellAll();
    clearAway();
    _scene.wait(1);
    theEnd();
}

// 0x0036 in paga3.018
void CgaEnding::tellAll() {
    _screen.clear();
    if (!under("P3CGAP1.PCC", {751, 755}) || !under("P3CGAP2.PCC", {759}) || !under("P3CGAP3.PCC", {761, 766, 772}) ||
        !under("P3CGAP4.PCC", {778, 781}) || !under("P3CGAP5.PCC", {784, 787, 793, 799, 804, 810, 816, 821}) ||
        !under("P3CGASHO.PCC", {826, 831}) || !under("P3CGANIG.PCC", {836, 841, 846}) || !under("P3CGAP5.PCC", {850}))
        return;
    inBox({854});
    if (!under("P3CGAP6.PCC", {862, 866, 870, 874, 878, 882, 886, 890, 893, 898}))
        return;
    inBox({901, 909, 915, 923, 930, 935});
    under("P3CGAP7.PCC", {942, 945, 950, 952});
}

// 0x0517 and 0x0632
bool CgaEnding::under(std::string_view picture, std::initializer_list<int> messages) {
    constexpr int kLongestSeconds = 17;
    constexpr Rect kText(0, 146, 320, 200);
    _screen.picture(load(picture), {35, 0});
    for (const int message : messages) {
        _screen.message(message);
        _console.controls().forget();
        const Console::Answer answer = _console.nextKey(Scene::ticksIn(kLongestSeconds));
        _screen.fill(kText, ega::kBlack);
        if (answer == Console::Answer::kBack || _console.isLeaving())
            return false;
    }
    return true;
}

// 0x070c
void CgaEnding::inBox(std::initializer_list<int> messages) {
    constexpr Rect kBox(53, 40, 269, 142);
    constexpr Rect kInside(62, 46, 260, 133);
    clearAway();
    openBox(_screen, _console, kBox);
    for (const int message : messages) {
        _screen.fill(kInside, ega::kBlack);
        _screen.message(message);
        _screen.message(kPressAnyKey);
        waitForAnyKey();
        _screen.text(lines(kPressAnyKey), ega::kBlack);
    }
    clearAway();
}

// 0x7c5b in paga3.001
void CgaEnding::theEnd() {
    _screen.clear();
    _screen.picture(load("CGAEND.PCC"), {30, 5});
    _scene.wait(2);
    lastPages();
    clearAway();
}

} // namespace reluva::paganitzu::part3
