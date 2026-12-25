// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part3/ending.h"

#include "common/random.h"
#include "engines/paganitzu/part3/battle.h"
#include "engines/paganitzu/part3/warble.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace reluva::paganitzu::part3 {

namespace {

constexpr Point kPictureAt(35, 27);
constexpr int kAlsY = 82;
constexpr int kPressAnyKey = 713;
constexpr Rect kAlsPicture(115, 0, 229, 88); // in EGAALSP2, his ghost's, with its mask below
constexpr Rect kAlsMask(115, 90, 229, 178);
constexpr Rect kAlivePicture(0, 0, 114, 88);
constexpr Rect kAliveMask(0, 90, 114, 178);

} // namespace

void Ending::play() {
    skullSendsAl();
    throughTime();
    mariaComes();
    mariaSpeaks();
    toTheHut();
    devascoSpeaks();
    alLives();
    plans();
    theWeek();
    atNight();
    backInTime();
    Battle(_scene).play();
    theEnd();
}

// 0x03de
void Ending::skullSendsAl() {
    const Surface sheet = load("EGAALSP2.PCC");
    _al = piece(sheet, kAlsPicture);
    _alsMask = piece(sheet, kAlsMask);
    _scene.darken();
    _screen.clear();
    _screen.picture(load("EGASKSM.PCC"), kPictureAt);
    alWalksIn(40);
    say(322);
    rest(3);
    _screen.text(lines(322), ega::kBlack);
    for (const int message : {324, 327, 330, 333, 335})
        tell(message, 3);
}

// 0x4fc7
void Ending::alWalksIn(int end) {
    constexpr int kStep = 2;
    constexpr int kTicks = 2;
    const Surface behind = _screen.grab({35, 72, 189, 170});
    _page.clear();
    _page.picture(_screen.screen(), {});
    const auto show = [&](int x) {
        _page.picture(behind, {35, 72});
        figure(_page, _al, _alsMask, {x, kAlsY});
        // What of him is beside the picture and below it.
        _page.fill({0, kAlsY, 35, kAlsY + 90}, ega::kBlack);
        _page.fill({0, 170, x + 130, 190}, ega::kBlack);
        _scene.turnPage();
    };
    show(0);
    _scene.fadeIn();
    for (int x = kStep; x < end; x += 2 * kStep)
        for (const int at : {x, x + kStep}) {
            _console.delay(kTicks);
            show(at);
        }
}

// 0x0941
void Ending::throughTime() {
    constexpr int kRings = 3; // colours that go outwards in turn
    constexpr int kRingMs = 20;
    const auto colorAll = [&](std::array<uint8_t, 4> first) {
        Console::Colors colors = _console.colors();
        std::copy(first.begin(), first.end(), colors.begin());
        _console.setColors(colors);
    };
    colorAll({ega::kWhite, ega::kLightBlue, ega::kWhite, ega::kWhite});
    _screen.clear();
    if (_console.isSoundOn())
        _console.play(warble(true, _scene.random()));
    _console.delay(2);
    _screen.picture(load("COSMO.PCC"), {});
    _console.delay(2);
    colorAll({ega::kBlack, ega::kLightBlue, ega::kBlack, ega::kBlack});
    const uint64_t until = _console.tick() + uint64_t(Scene::ticksIn(4));
    for (int lit = 0; _console.tick() < until && !_console.isLeaving(); lit = (lit + 1) % kRings) {
        constexpr std::array<int, kRings> kOrder{3, 2, 1};
        for (const int ring : kOrder)
            _console.setColor(ring, ring == kOrder.at(size_t(lit)) ? ega::kLightBlue : ega::kBlack);
        _console.pause(kRingMs);
    }
    _scene.darken();
}

// 0x0b7a
void Ending::mariaComes() {
    constexpr Point kPyramidAt(27, 0);
    constexpr Point kAlAt(30, 102);
    constexpr int kMariasY = 109;
    constexpr int kStep = 4;
    constexpr int kTicks = 4;
    const Surface pyramid = load("PAGANITZ.PCC");
    const Surface sheet = load("EGAALSP2.PCC");
    const Surface maria = piece(sheet, {230, 8, 299, 88});
    const Surface mariasMask = piece(sheet, {230, 98, 299, 178});
    _screen.clear();
    _screen.picture(pyramid, kPyramidAt);
    _scene.fadeIn();
    rest(2);
    _screen.outlined(lines(338));
    rest(4);
    _screen.picture(pyramid, kPyramidAt);
    rest(3);
    flashToWhite();
    figure(_screen, _al, _alsMask, kAlAt);
    if (_console.isSoundOn())
        _console.play(warble(false, _scene.random()));
    flashBack();
    hold(_console.tick(), 4);

    const Surface behind = _screen.grab({220, kMariasY, 320, 190});
    for (int x = 300; x > 220 && !_console.isLeaving(); x -= kStep) {
        _page.picture(_screen.screen(), {});
        _page.picture(behind, {220, kMariasY});
        figure(_page, maria, mariasMask, {x, kMariasY});
        _scene.turnPage();
        _console.delay(kTicks);
    }
}

// 0x109c
void Ending::mariaSpeaks() {
    constexpr Rect kMariasWords(190, 60, 320, 196);
    _page.clear();
    _page.picture(load("OMICLOSE.PCC"), kPictureAt);
    _scene.turnPage();
    rest(1);
    for (const int message : {339, 340, 343, 346})
        tell(message, 3);
    _scene.turnPage();
    const Surface behind = _screen.grab(kMariasWords);
    _screen.outlined(lines(349));
    hold(_console.tick(), 4);
    _screen.picture(behind, {kMariasWords.left, kMariasWords.top});
    _scene.fadeOut();
    _screen.clear();
    _screen.message(353);
    _screen.message(kPressAnyKey);
    showYellow();
    waitForAnyKey();
    hideYellow();
}

// 0x144b
void Ending::toTheHut() {
    constexpr Rect kWords(18, 60, 181, 91);
    _screen.clear();
    _screen.picture(load("EXTHUT.PCC"), {});
    const Surface behind = _screen.grab(kWords);
    _scene.fadeIn();
    rest(2);
    for (const int message : {362, 365, 367}) {
        _screen.outlined(lines(message));
        rest(5);
        _screen.picture(behind, {kWords.left, kWords.top});
    }
    rest(1);
    _scene.fadeOut();
}

// 0x17b1
void Ending::devascoSpeaks() {
    _screen.clear();
    _screen.picture(load("HUTINT2.PCC"), kPictureAt);
    alWalksIn(30);
    for (const int message : {369, 372, 375})
        tell(message, 3);
    tell(378, 2);
    silence(_scene.art().endingTexts.silence, {85, 8, 246, 15});
    tell(379, 3);
    silence(_scene.art().endingTexts.moreSilence, {66, 8, 301, 15});
}

void Ending::silence(const MessageLine &line, Rect area) {
    constexpr int kShownTicks = 15;
    constexpr int kGoneTicks = 4;
    const uint64_t until = _console.tick() + uint64_t(Scene::ticksIn(10));
    while (_console.tick() < until && !_console.isLeaving()) {
        _screen.text({&line, 1});
        restFor(kShownTicks);
        _screen.fill(area, ega::kBlack);
        restFor(kGoneTicks);
    }
}

/** Devasco makes the ghost a man again (0x1d44). */
void Ending::alLives() {
    say(380);
    const uint64_t said = _console.tick();
    const Surface sheet = load("EGAALSP2.PCC");
    _page.clear();
    _page.picture(load("HUTINT2.PCC"), kPictureAt);
    figure(_page, piece(sheet, kAlivePicture), piece(sheet, kAliveMask), {30, kAlsY});
    hold(said, 4);
    unsay(380);
    const uint64_t until = _console.tick() + uint64_t(Scene::ticksIn(2));
    if (_console.isSoundOn())
        _console.play(warble(false, _scene.random()));
    while (_console.tick() < until && !_console.isLeaving())
        for (int i = 0; i < 2; ++i) {
            _scene.turnPage();
            _console.delay(1);
        }
    _scene.turnPage();
}

void Ending::waitTillRead(int seconds) {
    hold(_shownAt, seconds);
}

void Ending::nextPlan(int message, int seconds) {
    constexpr int kDarkTicks = 6;
    constexpr Point kStripAt(35, 116);
    _page.clear();
    _page.picture(_strip, kStripAt);
    _page.message(message);
    waitTillRead(seconds);
    hideYellow();
    _scene.turnPage();
    _console.delay(kDarkTicks);
    showYellow();
    _shownAt = _console.tick();
}

// 0x206c
void Ending::plans() {
    constexpr Rect kStrip(35, 81, 285, 156);
    _strip = _screen.grab(kStrip);
    _shownAt = _console.tick();
    _page.clear();
    _page.picture(_strip, {35, 116});
    _page.message(383);
    waitTillRead(2);
    _console.setColor(ega::kYellow, ega::kBlack);
    _scene.turnPage();
    rest(1);
    showYellow();
    _shownAt = _console.tick();
    for (const int message : {392, 404, 414, 426})
        nextPlan(message, 25);
    // Al has gone from the hut by the last one.
    _page.clear();
    _page.picture(load("HUTINT2.PCC"), kPictureAt);
    _strip = _page.grab(kStrip);
    nextPlan(431, 10);
}

// 0x2671
void Ending::theWeek() {
    constexpr Point kAt(35, 57);
    const Surface relics = load("OMISHOW2.PCC");
    const auto prepare = [&](int message) {
        _page.clear();
        _page.picture(relics, kAt);
        _page.message(message);
    };
    prepare(436);
    waitTillRead(10);
    _scene.fadeOut();
    _scene.turnPage();
    _scene.fadeIn();
    _console.setColor(ega::kLightMagenta, ega::kYellow); // or Al's scarf would fade with the texts
    _shownAt = _console.tick();
    for (const auto &[message, seconds] : {std::pair(441, 10), std::pair(447, 17)}) {
        prepare(message);
        waitTillRead(seconds);
        hideYellow();
        _scene.turnPage();
        showYellow();
        _shownAt = _console.tick();
    }
}

// 0x2916
void Ending::atNight() {
    constexpr Point kAt(35, 57);
    constexpr Rect kPicture(0, 0, 248, 143);
    constexpr Point kHandsAt(145, 111);
    const Surface sheet = load("NIGHT.PCC");
    const Surface night = piece(sheet, kPicture);
    const Surface hands = piece(sheet, {58, 143, 104, 180});
    _fire = {piece(sheet, {0, 143, 29, 182}), piece(sheet, {29, 143, 58, 182})};
    _river = {piece(sheet, {104, 143, 117, 156}), piece(sheet, {104, 156, 117, 169})};
    waitTillRead(12);
    _scene.fadeOut();
    _screen.clear();
    _screen.picture(night, kAt);
    _scene.fadeIn();
    sit(2);
    speakByFire(453, 6);
    say(459);
    sit(2);
    _screen.picture(hands, kHandsAt);
    sit(3);
    unsay(459);
    sit(5);
    _screen.picture(night, kAt);
    speakByFire(461, 4);
    speakByFire(464, 5, true);
    speakByFire(467, 6);
    speakByFire(472, 4, true);
    sit(10, &_scene.art().endingTexts.stunnedSilence);
    _screen.fill({104, 8, 246, 15}, ega::kBlack);
    for (const auto &[message, seconds] : {std::pair(475, 6), std::pair(481, 2), std::pair(482, 2), std::pair(483, 4),
                                           std::pair(486, 4), std::pair(488, 6), std::pair(493, 6)})
        speakByFire(message, seconds);
    sit(3);
    _scene.fadeOut();
}

void Ending::speakByFire(int message, int seconds, bool goesAtOnce) {
    say(message);
    sit(seconds);
    if (goesAtOnce)
        _screen.text(lines(message), ega::kBlack);
    else
        unsay(message);
}

// 0x4d8e
void Ending::sit(int seconds, const MessageLine *line) {
    constexpr Point kFireAt(93, 143);
    constexpr Point kRiverAt(243, 130);
    constexpr int kRiverPictures = 5; // one of them the sparkle, and never twice on end
    constexpr int kBlinkSteps = 14;
    constexpr int kStepsShown = 9;
    const uint64_t until = _console.tick() + uint64_t(Scene::ticksIn(seconds));
    for (int step = 0; _console.tick() < until && !_console.isLeaving(); ++step) {
        _sparkle = _sparkle == 1 ? 2 : 1 + int(random::below(_scene.random(), kRiverPictures));
        _flame = 1 - _flame;
        _screen.picture(_fire.at(1 - _flame), kFireAt);
        _screen.picture(_river.at(_sparkle == 1 ? 1 : 0), kRiverAt);
        if (line && step % kBlinkSteps == 0)
            _screen.text({line, 1});
        if (line && step % kBlinkSteps == kStepsShown)
            _screen.fill({104, 8, 246, 15}, ega::kBlack);
        restFor(2);
    }
}

// 0x3037
void Ending::backInTime() {
    constexpr int kSpellSeconds = 6;
    const Surface sheet = load("EGAALSP2.PCC");
    _screen.clear();
    _screen.picture(load("HUTINT2.PCC"), kPictureAt);
    figure(_screen, piece(sheet, kAlivePicture), piece(sheet, kAliveMask), {30, kAlsY});
    _scene.fadeIn();
    _console.setColor(ega::kYellow, ega::kBlack);
    for (const auto &[message, seconds] : {std::pair(507, 5), std::pair(509, kSpellSeconds)}) {
        _screen.message(message);
        showYellow();
        rest(seconds);
        hideYellow();
        _screen.fill({0, 0, 320, 23}, ega::kBlack);
    }
    flashToWhite();
    if (_console.isSoundOn())
        _console.play(warble(true, _scene.random()));
    _screen.clear();
    rest(1);
    flashBack();
    _scene.fadeOut();
    _screen.message(497);
    _screen.message(kPressAnyKey);
    showYellow();
    waitForAnyKey();
    hideYellow();
}

// 0x7ae0 in paga3.001, before it comes to the scores
void Ending::theEnd() {
    constexpr Rect kWords(0, 64, 269, 120);
    constexpr Rect kPrompt(0, 193, 320, 200);
    _scene.darken();
    _screen.clear();
    _screen.picture(piece(load("FINALSP.PCC"), kWords), {30, 5});
    _scene.fadeIn();
    _console.delay(Scene::ticksIn(2));
    for (const auto &[message, clearedFrom] : {std::pair(714, 75), std::pair(724, 65), std::pair(747, 0)}) {
        _screen.message(message);
        _screen.message(kPressAnyKey);
        waitForAnyKey();
        _screen.fill(kPrompt, ega::kBlack);
        if (clearedFrom != 0)
            _screen.fill({0, clearedFrom, 320, 200}, ega::kBlack);
    }
    _scene.fadeOut();
    _screen.clear();
}

} // namespace reluva::paganitzu::part3
