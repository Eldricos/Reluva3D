// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part3/battle.h"

#include "common/random.h"
#include "engines/paganitzu/part3/warble.h"
#include "engines/paganitzu/ui/boxes.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <utility>

namespace reluva::paganitzu::part3 {

namespace {

constexpr Point kFireAt(65, 50);
constexpr Point kOtherFireAt(232, 50);
constexpr Point kAlAt(95, 101);
constexpr Point kDevascoAt(138, 89);
constexpr Point kOmigoshAt(214, 141);

// Where the messages are.
constexpr Rect kDevascosWords(193, 63, 320, 109);
constexpr Rect kOmigoshsWords(193, 74, 320, 138);
constexpr Rect kAlsWords(2, 82, 129, 110);
constexpr Rect kSpiritsWords(193, 63, 320, 151);
constexpr Rect kAbove(64, 4, 276, 31);

constexpr int kStepTicks = 2;
constexpr uint8_t kGlow = ega::kLightBlue; // what glows in the pictures

} // namespace

// 0x34f2, and 08dd:0d90 from spiritLeaves() on
void Battle::play() {
    loadPictures();
    theTwoArrive();
    omigoshComes();
    alStrikes();
    omigoshInPain();
    spiritLeaves();
    pitOpens();
    spiritReturns();
    devascoLeaps();
    afterwards();
    atSunset();
}

void Battle::loadPictures() {
    const Surface men = load("ENDBL1.PCC");
    for (size_t i = 0; i < _als.size(); ++i) {
        const int x = int(i) * 35;
        _als.at(i) = piece(men, {x, 0, x + 34, 59});
    }
    for (size_t i = 0; i < _devascos.size(); ++i) {
        const int x = int(i) * 61;
        _devascos.at(i) = piece(men, {x, 60, x + 60, 127});
        _leaps.at(i) = piece(men, {x, 128, x + 60, 195});
    }
    const Surface maria = load("ENDBL2.PCC");
    for (size_t i = 0; i < _omigoshs.size(); ++i) {
        const Point at(int(i % 4) * 74, int(i / 4) * 55);
        _omigoshs.at(i) = piece(maria, {at.x, at.y, at.x + 73, at.y + 54});
    }
    _fires = {piece(maria, {0, 165, 35, 177}), piece(maria, {36, 165, 71, 177})};
    const Surface last = load("FINALSP.PCC");
    for (size_t i = 0; i < _faces.size(); ++i) {
        const int x = int(i) * 51;
        _faces.at(i) = piece(last, {x, 0, x + (i == 3 ? 51 : 50), 61});
    }
    _embraces = {piece(last, {0, 121, 60, 188}), piece(last, {61, 121, 121, 188})};
    _spirits = {piece(last, {204, 0, 224, 21}), piece(last, {226, 0, 251, 21})};
    _spiritMasks = {piece(last, {204, 22, 224, 43}), piece(last, {226, 22, 251, 43})};
}

void Battle::theTwoArrive() {
    _screen.clear();
    _screen.picture(load("SKARENA.PCC"), {});
    _scene.fadeIn();
    burn(4);
    speak(512, {83, 123, 252, 142}, 5);
    burn(3);
    flashToWhite();
    if (_console.isSoundOn())
        _console.play(warble(false, _scene.random()));
    al(0);
    devasco(0);
    flashBack();
    burn(1);
    speak(514, kDevascosWords, 5);
    speak(519, kDevascosWords, 5);
    speak(524, kDevascosWords, 3);
    burn(1);
    devasco(1);
    burn(3);
}

// 0x3d08
void Battle::omigoshComes() {
    flashToWhite();
    if (_console.isSoundOn())
        _console.play(warble(false, _scene.random()));
    omigosh(0);
    flashBack();
    burn(1);
    for (const auto &[message, seconds] : {std::pair(526, 6), std::pair(531, 6), std::pair(536, 6), std::pair(541, 6),
                                           std::pair(546, 7), std::pair(553, 6), std::pair(558, 6)})
        speak(message, kOmigoshsWords, seconds);
}

/** Al can't, and drops the dagger (0x4098). */
void Battle::alStrikes() {
    burn(5);
    al(1);
    speak(561, kAlsWords, 5);
    burn(5);
    for (const size_t picture : {2, 3, 4}) {
        al(picture);
        _console.delay(kStepTicks);
    }
    if (_console.isSoundOn()) {
        const std::array<Beep, 2> dagger{{{40 + int(random::below(_scene.random(), 50)), .05F}, {2000, .05F}}};
        _console.play(dagger);
    }
    burn(3);
    al(5);
    speak(564, kOmigoshsWords, 6);
    omigosh(1);
    speak(569, kOmigoshsWords, 6);
}

// 0x537f
void Battle::omigoshInPain() {
    constexpr Rect kWindow(231, 73, 287, 140);
    constexpr std::array<Beep, 3> kStroke{{{600, .1F}, {400, .1F}, {200, .1F}}};
    const Surface behind = _screen.grab(kWindow);
    _console.delay(10);
    _console.setColor(ega::kBlack, ega::kLightGreen);
    const uint64_t struck = _console.tick();
    if (_console.isSoundOn())
        _console.play(kStroke);
    hold(struck, 2);
    _console.setColor(ega::kBlack, ega::kBlack);
    pain(2, false);
    openBox(_screen, _console, kWindow, {ega::kMagenta, ega::kLightMagenta});
    showFace(3);
    pain(2, false);
    for (const auto &[face, falters] :
         {std::pair(1, true), std::pair(2, true), std::pair(1, true), std::pair(0, false), std::pair(1, true)}) {
        showFace(face);
        pain(2, falters);
    }
    _console.setColor(kGlow, ega::kBlack);
    showFace(2);
    omigosh(1);
    al(6);

    tearFalls();
    al(5);
    const Surface behindWords = _screen.grab(kAlsWords);
    _screen.outlined({&_scene.art().endingTexts.maria, 1});
    burn(2);
    _screen.picture(behindWords, {kAlsWords.left, kAlsWords.top});
    burn(3);
    _screen.picture(behind, {kWindow.left, kWindow.top});
    burn(1);
    _console.setColor(kGlow, kGlow);
}

void Battle::showFace(int face) {
    _screen.picture(_faces.at(size_t(face)), {234, 77});
}

// 0x5422
void Battle::pain(int seconds, bool mayFalter) {
    constexpr int kStepMs = 30; // about, on DOSBox at 8,000 cycles: the original goes as fast as the PC can
    const uint64_t until = _console.tick() + uint64_t(Scene::ticksIn(seconds));
    while (_console.tick() < until && !_console.isLeaving()) {
        _phase = 1 - _phase;
        const bool falters = mayFalter && random::below(_scene.random(), 2) == 1;
        const bool glows = !falters && _phase == 0;
        _console.setColor(kGlow, falters ? ega::kBlack : (glows ? ega::kLightRed : ega::kYellow));
        omigosh(glows ? 2 : 1);
        al(glows ? 7 : 6);
        if (!falters && _console.isSoundOn()) {
            const std::array<Beep, 1> hum{{{glows ? 225 : 65, .05F}}};
            _console.play(hum);
        }
        _console.pause(kStepMs);
    }
}

// 0x4918
void Battle::tearFalls() {
    constexpr int kX = 256;
    _screen.line({kX, 101}, {kX, 102}, ega::kGray);
    rest(1);
    omigosh(3);
    _screen.line({kX, 101}, {kX, 103}, ega::kGray);
    _console.delay(10);
    _screen.line({kX, 105}, {kX, 105}, ega::kGray);
}

// 08dd:1132
void Battle::spiritLeaves() {
    constexpr Point kLeavesFrom(205, 141);
    constexpr size_t kFalls = 4; // the first of eight pictures
    constexpr size_t kOut = 9;   // from this one on, the spirit is
    burn(1);
    omigosh(9);
    _console.delay(10);
    for (int i = 0; i < stepsIn(1); ++i) {
        omigosh(kFalls + size_t(i % 2));
        _console.delay(kStepTicks);
    }
    const Surface behind = _screen.grab(kOmigoshsWords);
    _behindSpirit = _screen.grab({203, 141, 228, 162});
    _screen.outlined(lines(575));
    burn(2);
    for (size_t picture = kFalls; picture < _omigoshs.size(); ++picture) {
        omigosh(picture);
        if (picture >= kOut)
            figure(_screen, _spirits[0], _spiritMasks[0], kLeavesFrom);
        if (picture == kOut)
            _console.delay(17);
        if (picture + 1 == _omigoshs.size() && _console.isSoundOn()) {
            constexpr std::array<Beep, 1> kFallen{{{200, .05F}}};
            _console.play(kFallen);
        }
        _console.delay(kStepTicks);
    }
    burn(2);
    _spiritAt = {203, 141};
    takeSpiritAway();
    omigosh(11);
    _screen.picture(behind, {kOmigoshsWords.left, kOmigoshsWords.top});
    _behindSpirit = _screen.grab({203, 141, 228, 162});
    hover(1);
    hoverFor(1);
    speakOfSpirit(577, kOmigoshsWords, 4);
    speakOfSpirit(582, kOmigoshsWords, 4);
}

// 08dd:19e0
void Battle::pitOpens() {
    speakOfSpirit(585, kAbove, 6);
    hover(2);
    for (const size_t picture : {2, 3, 4}) {
        devasco(picture);
        hoverFor(2);
    }
    speakOfSpirit(588, kAbove, 6);
    takeSpiritAway();
    for (Point at(200, 139); at.x >= 158; at.x -= 3, at.y -= 2)
        hoverTo(at);
    // For as long as the next pictures take to load, it's seen above the pit.
    _spiritAt = {154, 105};
    _behindSpirit = _screen.grab({154, 105, 179, 126});
    figure(_screen, _spirits[0], _spiritMasks[0], {156, 105});
    _console.delay(1);
    takeSpiritAway();
    for (int y = 113; y <= 133; y += 2)
        hoverTo({154, y});
}

// 08dd:2241
void Battle::spiritReturns() {
    constexpr int kStruggles = 50;
    constexpr int kX = 154;
    const Surface behind = _screen.grab(kSpiritsWords);
    _screen.outlined(lines(591));
    for (int i = 1; i <= kStruggles; ++i)
        hoverTo({kX, i % 2 ? 134 : 133});
    _screen.picture(behind, {kSpiritsWords.left, kSpiritsWords.top});
    hoverFor(5);
    takeSpiritAway();
    for (int y = 132; y >= 106; --y)
        hoverTo({kX, y});
    // It hangs a pixel above what was last kept of the picture behind it, which the original puts there with it.
    _spiritAt = {kX, 105};
    hover(2);
    for (const int message : {592, 596, 601, 606, 610, 613})
        speakOfSpirit(message, kSpiritsWords, 4);
}

// 08dd:2783
void Battle::devascoLeaps() {
    constexpr int kTicks = 4;
    const Surface behind = _screen.grab(kSpiritsWords);
    for (size_t i = 0; i < _leaps.size(); ++i) {
        _screen.picture(_leaps.at(i), kDevascoAt);
        if (i == 1)
            _screen.outlined({&_scene.art().endingTexts.scream, 1});
        _console.delay(kTicks);
    }
    burn(3);
    _screen.picture(behind, {kSpiritsWords.left, kSpiritsWords.top});
    _screen.picture(_leaps.back(), kDevascoAt); // an edge of him was in the picture put back
    burn(2);
    omigosh(3);
}

// 08dd:2a89
void Battle::afterwards() {
    constexpr Rect kAlSays(16, 79, 138, 146);
    constexpr Rect kMariaSays(198, 79, 320, 146);
    constexpr Rect kSkullSays(54, 4, 291, 31);
    struct Speech {
        int message;
        const Rect &box;
        int seconds;
    };
    const auto speakAll = [&](std::initializer_list<Speech> speeches) {
        for (const Speech &speech : speeches)
            speak(speech.message, speech.box, speech.seconds);
    };
    speak(615, {223, 124, 320, 132}, 3);
    speak(616, kAlsWords, 3);
    _screen.picture(load("SKARENA.PCC"), {});
    _screen.picture(_embraces[0], kDevascoAt);
    speakAll({{619, kAlSays, 4},
              {621, kMariaSays, 4},
              {623, kAlSays, 4},
              {625, kMariaSays, 4},
              {629, kMariaSays, 4},
              {631, kAlSays, 4},
              {632, kAlSays, 6}});
    // They turn to the skull while it speaks, and to each other again at the message below.
    const Surface above = _screen.grab(kSkullSays);
    _screen.outlined(lines(638));
    _screen.picture(_embraces[1], kDevascoAt);
    burn(5);
    _screen.picture(above, {kSkullSays.left, kSkullSays.top});
    speakAll({{639, kAlSays, 5},
              {644, kSkullSays, 7},
              {647, kSkullSays, 7},
              {650, kSkullSays, 7},
              {653, kSkullSays, 7},
              {656, kAlSays, 5},
              {662, kSkullSays, 7},
              {664, kAlSays, 3},
              {665, kSkullSays, 7},
              {668, kAlSays, 5}});
    _screen.picture(_embraces[0], kDevascoAt);
    speakAll({{673, kAlSays, 5}, {677, kAlSays, 4}, {680, kAlSays, 5}, {684, kSkullSays, 7}});
}

// 08dd:35c9
void Battle::atSunset() {
    const Surface sunset = load("SUNSET1.PCC");
    flashToWhite();
    if (_console.isSoundOn())
        _console.play(warble(true, _scene.random()));
    _screen.clear();
    _screen.picture(sunset, {});
    flashBack();
    rest(4);
    for (const auto &[message, seconds] :
         {std::pair(687, 3), std::pair(688, 3), std::pair(689, 6), std::pair(695, 5), std::pair(698, 5),
          std::pair(701, 5), std::pair(705, 7), std::pair(711, 5)}) {
        if (message == 711)
            rest(3);
        _screen.outlined(lines(message));
        rest(seconds);
        _screen.picture(sunset, {});
    }
    rest(1);
    _scene.fadeOut();
    _screen.clear();
    rest(1);
}

// 0x5251
void Battle::burn(int seconds) {
    for (int i = 0; i < stepsIn(seconds) && !_console.isLeaving(); ++i) {
        _phase = 1 - _phase;
        flames();
        _console.delay(kStepTicks);
    }
}

void Battle::flames() {
    _screen.picture(_fires.at(_phase), kFireAt);
    _screen.picture(_fires.at(1 - _phase), kOtherFireAt);
}

// 08dd:3ab3
void Battle::hoverFor(int steps) {
    constexpr std::array<int, 2> kInset{2, 0};
    for (int i = 0; i < steps && !_console.isLeaving(); ++i) {
        _phase = 1 - _phase;
        takeSpiritAway();
        _behindSpirit = _screen.grab({_spiritAt.x, _spiritAt.y, _spiritAt.x + 25, _spiritAt.y + 21});
        figure(_screen, _spirits.at(_phase), _spiritMasks.at(_phase), {_spiritAt.x + kInset.at(_phase), _spiritAt.y});
        flames();
        _console.delay(kStepTicks);
    }
}

void Battle::hoverTo(Point at) {
    _spiritAt = at;
    _behindSpirit = _screen.grab({at.x, at.y, at.x + 25, at.y + 21});
    hoverFor(1);
    takeSpiritAway();
}

void Battle::takeSpiritAway() {
    _screen.picture(_behindSpirit, _spiritAt);
}

void Battle::speak(int message, Rect box, int seconds) {
    const Surface behind = _screen.grab(box);
    _screen.outlined(lines(message));
    burn(seconds);
    _screen.picture(behind, {box.left, box.top});
}

void Battle::speakOfSpirit(int message, Rect box, int seconds) {
    const Surface behind = _screen.grab(box);
    _screen.outlined(lines(message));
    hover(seconds);
    _screen.picture(behind, {box.left, box.top});
}

void Battle::al(size_t picture) {
    _screen.picture(_als.at(picture), kAlAt);
}

void Battle::devasco(size_t picture) {
    _screen.picture(_devascos.at(picture), kDevascoAt);
}

void Battle::omigosh(size_t picture) {
    _screen.picture(_omigoshs.at(picture), kOmigoshAt);
}

} // namespace reluva::paganitzu::part3
