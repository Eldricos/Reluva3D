// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part2/middle_scene.h"

#include "common/random.h"
#include "engines/paganitzu/part2/lightning.h"
#include "engines/paganitzu/ui/boxes.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::paganitzu::part2 {

namespace {

constexpr Point kAlsFaceAt(151, 35);
constexpr int kAlsBackX = 62;
constexpr int kAlsBackY = 120;
constexpr Rect kSkullsBox(225, 0, 320, 66);

/** The pictures in `sceneTiles`: the flames' four, and Al's eyes from open to shut. */
constexpr size_t kFlames = 0;
constexpr size_t kEyes = 4;
constexpr int kPictures = 4;

// What Al's back is seen in as he rises before the skull: the scene keeps these till its end (0x06b4).
constexpr Console::Colors kInTheDark{0, 12, 8, 6, 0, 4, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0};

} // namespace

// 0746:00c0
void MiddleScene::play() {
    alEnters();
    say(421);
    lightning(kLightning);
    burn(5);
    unsay(421);
    skullSays({422, 427, 433});
    _scene.turnPage();
    think(439, 4);
    think(441, 5);
    think(455, 4);
    think(457, 5);
    think(471, 4);
    think(473, 5);
    think(482, 3);
    think(484, 5);
    think(493, 3);
    _scene.turnPage();
    skullSays({496, 501, 507, 509, 516, 518, 524, 525, 530, 531});
    _scene.turnPage();
    think(536, 3);
    think(538, 5);
    think(547, 3);
    alLeaves();
    if (!goesOn())
        return;
    _screen.picture(load("SKULLE.PCC"), {});
    if (_screen.isCga())
        takeAlAway();
    for (const auto &[message, times] : {std::pair(550, 5), std::pair(553, 8)}) {
        say(message);
        burn(times);
        unsay(message);
    }
    if (_screen.isCga())
        clearAway();
    else
        _scene.fadeOut();
    _console.setColor(13, 12);
    sayFor(556, 3);
    lightning(kLightning);
    _console.setColor(13, ega::kRed);
    _console.delay(1);
    _screen.clear();
    _scene.fadeIn();
}

void MiddleScene::alEnters() {
    constexpr int kSlidesMs = 450;
    constexpr int kStride = 8;
    const Surface alsFace = load("ALTALKE.PCC");
    const Surface alsBack = load("ALSBACKE.PCC");
    _screen.clear();
    _console.setColors(Console::kOwnColors);
    _scene.appear(Reveal::kFromRight, alsFace, kAlsFaceAt, 8, kSlidesMs);
    sayFor(616, 3);
    _scene.fadeOut();
    _screen.clear();
    if (_screen.isCga()) {
        _screen.picture(alsBack, {kAlsBackX, kAlsBackY});
        _scene.wait(1);
        _scene.appear(Reveal::kScattered, load("SKULLE.PCC"), {});
        _scene.page().clear();
        _scene.page().picture(alsFace, kAlsFaceAt);
        return;
    }
    _screen.picture(load("SKULLE.PCC"), {});
    _console.setColors(kInTheDark);
    for (int from = 198; from >= 128 && goesOn(); from -= kStride) {
        for (int y = from; y >= from - kStride; y -= 2) {
            _screen.picture(alsBack, {kAlsBackX, y});
            _console.delay(1);
        }
        for (int y = from - kStride; y <= from - 6; y += 2) {
            _screen.picture(alsBack, {kAlsBackX, y});
            _screen.fill({70, from - 10, 191, y + 3}, ega::kBlack);
            _console.delay(1);
        }
    }
    _screen.picture(load("BACK2.PCC"), {kAlsBackX, kAlsBackY});
    Painter &page = _scene.page();
    page.clear();
    page.picture(alsFace, kAlsFaceAt);

    // The rest of the colours come up around those five (0x50f2).
    Console::Colors colors = kInTheDark;
    const auto show = [&] {
        _console.setColors(colors);
        _console.delay(1);
    };
    colors[14] = colors[15] = 1;
    show();
    colors[15] = 8;
    colors[14] = 4;
    colors[11] = 1;
    show();
    for (size_t color = 9; color < colors.size(); ++color)
        colors.at(color) = uint8_t(color - 8);
    colors[8] = 1;
    show();
    for (const uint8_t color : {4, 6, 8, 9, 10, 11, 12, 13, 14, 15})
        colors.at(color) = color;
    _console.setColors(colors);
}

/** CGA's picture of the skull has Al before it: his back, drawn as the opposite of itself, leaves none of him. */
void MiddleScene::takeAlAway() {
    constexpr Rect kHisCoat(160, 180, 320, 200);
    const Surface alsBack = load("ALSBACKE.PCC");
    Surface shown = _screen.grab({kAlsBackX, kAlsBackY, kAlsBackX + alsBack.w, kAlsBackY + alsBack.h});
    for (int y = 0; y < shown.h; ++y)
        for (int x = 0; x < shown.w; ++x)
            *draw::at(shown, x, y) ^= *draw::at(alsBack, x, y);
    _screen.picture(shown, {kAlsBackX, kAlsBackY});
    _screen.fill(kHisCoat, ega::kBlack);
}

void MiddleScene::skullSays(std::initializer_list<int> messages) {
    if (!goesOn())
        return;
    const Surface behind = _screen.grab({kSkullsBox.left, kSkullsBox.top, kSkullsBox.left + 100, kSkullsBox.top + 65});
    openBox(_screen, _console, kSkullsBox);
    for (const int message : messages) {
        if (!goesOn())
            return;
        say(message);
        burn(8);
        unsay(message);
    }
    _screen.picture(behind, {kSkullsBox.left, kSkullsBox.top});
}

// 0x3ee0
void MiddleScene::burn(int times) {
    constexpr Point kLeftFire(54, 70);
    constexpr Point kRightFire(250, 70);
    constexpr std::array<size_t, 6> kOrder{0, 1, 2, 3, 2, 1};
    const std::vector<Surface> &tiles = _scene.art().sceneTiles;
    for (int i = 0; i < times; ++i)
        for (const size_t picture : kOrder) {
            if (!goesOn())
                return;
            _screen.picture(tiles, kFlames + picture, kRightFire);
            _screen.picture(tiles, kFlames + kPictures - 1 - picture, kLeftFire);
            _console.delay(2);
        }
}

void MiddleScene::think(int message, int seconds) {
    constexpr Point kEyesAt(195, 85);
    constexpr std::array<size_t, 8> kBlink{0, 1, 2, 3, 3, 2, 1, 0};
    constexpr int kTicksBetweenBlinks = 6; // on the average, near the original on DOSBox at 8,000 cycles (0x3c9d)
    if (!goesOn())
        return;
    say(message);
    const uint64_t until = _console.tick() + uint64_t(Scene::ticksIn(seconds));
    while (_console.tick() < until && goesOn()) {
        if (_screen.isCga() || random::below(_scene.random(), kTicksBetweenBlinks) != 0) {
            _console.delay(1);
            continue;
        }
        for (const size_t picture : kBlink) {
            _screen.picture(_scene.art().sceneTiles, kEyes + picture, kEyesAt);
            _console.delay(1);
        }
    }
    if (goesOn())
        unsay(message);
}

// 0x1212
void MiddleScene::alLeaves() {
    constexpr Rect kFace(151, 35, 315, 169);
    for (int x = kAlsFaceAt.x; x <= 319 && goesOn(); x += 5) {
        _screen.picture(_screen.grab(kFace), {kFace.left + 5, kFace.top});
        _screen.fill({x, 150, x + 6, 169}, ega::kBlack);
        _console.delay(1);
    }
}

bool MiddleScene::goesOn() {
    _isSkipped = _isSkipped || _console.isLeaving() || _console.controls().take(Command::kBack);
    return !_isSkipped;
}

} // namespace reluva::paganitzu::part2
