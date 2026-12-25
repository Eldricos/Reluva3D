// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part2/ending.h"

#include "engines/paganitzu/game/sounds.h"
#include "engines/paganitzu/part2/lightning.h"

#include <array>

namespace reluva::paganitzu::part2 {

namespace {

constexpr int kDaggerX = 157;
constexpr Point kAlAt(151, 39);
constexpr Point kOmigoshAt(10, 39);

} // namespace

void Ending::play() {
    do
        tell();
    while (askAgain({618, 623}, 630));
}

// 0746:170c
void Ending::tell() {
    constexpr int kAlSlidesMs = 450;
    _screen.clear();
    _console.setColors(Console::kOwnColors);
    _scene.appear(Reveal::kFromRight, load("BLUEAL.PCC"), {151, 35}, 8, kAlSlidesMs);
    sayOnce(557, 3);
    sayFor(559, 2);
    alAndOmigosh();
    daggerFlies();
    daggerHangs();
    daggerStrikes();
    still("BLUEOMI.PCC", kOmigoshAt);
    sayOnce(605, 5);
    sayOnce(611, 5);
    still("ALDEAD.PCC", {30, 120});
    sayOnce(614, 5);
    _scene.startAnew();
    _scene.fadeIn();
}

void Ending::alAndOmigosh() {
    still("OMIDAG.PCC", {5, 25});
    _scene.wait(2);
    sayOnce(561, 3);
    sayOnce(564, 2);
    sayOnce(565, 2);
    still("OMIALDAG.PCC", {58, 40});
    sayOnce(566, 3);
    sayOnce(570, 2);
    still("BLUEOMI.PCC", kOmigoshAt);
    sayOnce(571, 5);
    _scene.page().clear();
    _scene.page().picture(load("BLUEAL.PCC"), kAlAt);
    _scene.turnPage();
    sayOnce(583, 5);
    _scene.turnPage();
    sayOnce(590, 5);
}

/** The dagger leaves Al's hand (0x26d4). */
void Ending::daggerFlies() {
    constexpr Rect kHand(151, 54, 170, 66);
    const Surface struck = load("BLUEDIE.PCC");
    const Surface al = load("ALAWE.PCC");
    _scene.startAnew();
    _scene.fadeIn();
    _console.setColor(5, ega::kBlack);
    _screen.picture(al, {});
    sayFor(596, 3);
    _screen.picture(al, {});
    lightning(kLightning);
    lightning(kLightning);

    // The next picture of him is made, and the dagger's taken from it, while he speaks.
    Painter &page = _scene.page();
    page.clear();
    page.picture(struck, {23, 12});
    _daggerDown = page.grab({266, 136, 279, 155});
    _daggerTurning = page.grab({265, 110, 279, 115});
    _daggerUp = page.grab({266, 116, 279, 135});
    _daggerFlying = page.grab({256, 12, 313, 48});
    _alStruck = page.grab({12, 60, 211, 200});
    page.fill({256, 0, 320, 200}, ega::kBlack);
    sayOnce(600, 2);

    _screen.fill(kHand, ega::kBlack);
    for (int y = 48; y >= 46; --y) {
        move(_daggerDown, {kDaggerX, y});
        if (y < 48)
            _screen.fill({kHand.left, y + 18, kHand.right, y + 20}, ega::kBlack);
    }
}

// 0x2cdb
void Ending::daggerHangs() {
    constexpr int kLeft = 151;
    constexpr int kRight = 170;
    say(601);
    for (int y = 45; y >= 15; --y) {
        move(_daggerDown, {kDaggerX, y});
        _screen.fill({kLeft, y + 18, kRight, y + 21}, ega::kBlack);
    }
    for (int y = 15; y >= 12; --y) {
        _screen.picture(_daggerTurning, {kDaggerX - 1, y + 9});
        _screen.fill({kDaggerX - 1, y + 13, kRight, y + 25}, ega::kBlack);
        _screen.fill({kDaggerX - 1, y, kDaggerX, y + 25}, ega::kBlack);
        _console.delay(1);
    }
    for (int y = 12; y >= 2; --y) {
        move(_daggerUp, {kDaggerX, y});
        _screen.fill({kLeft, y + 19, kRight, y + 25}, ega::kBlack);
    }
    unsay(601);
    say(604);
    bob();
    bob();
    unsay(604);
    bob();
}

/** The dagger goes up and down over Al, the original's black lines crossing it (0x3b49). */
void Ending::bob() {
    int y = 2;
    int by = 1;
    for (int i = 0; i < 24 && !_console.isLeaving(); ++i) {
        y += by;
        if (y == 5)
            by = -1;
        if (y == 2)
            by = 1;
        _screen.picture(_daggerUp, {kDaggerX, y});
        _console.delay(2);
        _screen.fill({kDaggerX, 0, 170, 3}, ega::kBlack);
        if (by > 0)
            _screen.line({kDaggerX, 0}, {169, y + 3}, ega::kBlack);
        else
            _screen.fill({kDaggerX, y + 18, 170, y + 19}, ega::kBlack);
    }
}

/** The dagger falls, turns, and comes back through Al, who sinks (0x2f39). */
void Ending::daggerStrikes() {
    constexpr int kStopsAtX = 145;
    constexpr Rect kLeftOver(204, 60, 211, 200);
    constexpr Rect kSinking(6, 60, 205, 198);
    constexpr std::array<Beep, 2> kStroke{{{100, 0.5f}, {40, 0.5f}}};
    for (int y = 4; y <= 35; y += 4) {
        _screen.picture(_daggerUp, {kDaggerX, y});
        _screen.fill({151, y - 5, 170, y}, ega::kBlack);
        _console.delay(1);
    }
    _scene.turnPage();
    Point at(256, 12);
    move(_daggerFlying, at);
    while (at.x > kStopsAtX) {
        at.x -= 26;
        at.y += 13;
        _screen.fill({at.x + 57, at.y - 20, at.x + 84, at.y + 38}, ega::kBlack);
        move(_daggerFlying, at);
    }
    _screen.fill({at.x, at.y - 13, at.x + 84, at.y + 38}, ega::kBlack);
    _console.play(kStroke);
    _screen.picture(_alStruck, {6, 60});
    _screen.fill(kLeftOver, ega::kBlack);
    _scene.wait(1);
    for (int i = 0; i < 21; ++i) {
        _screen.picture(_screen.grab(kSinking), {kSinking.left, kSinking.top + 2});
        _console.delay(2);
    }
}

void Ending::move(const Surface &picture, Point at) {
    _screen.picture(picture, at);
    _console.delay(1);
}

} // namespace reluva::paganitzu::part2
