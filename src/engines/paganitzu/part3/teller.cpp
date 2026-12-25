// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/part3/teller.h"

#include "graphics/draw.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <utility>

namespace reluva::paganitzu::part3 {

Teller::Teller(Scene &scene) : Storyteller(scene), _page(scene.page()) {
}

// 0x6f61
void Teller::rest(int seconds) {
    restFor(Scene::ticksIn(seconds));
}

void Teller::restFor(int ticks) {
    if (_console.nextKey(ticks) != Console::Answer::kNone)
        _console.controls().forget();
}

void Teller::hold(uint64_t start, int seconds) {
    _console.waitForTick(start + uint64_t(Scene::ticksIn(seconds)));
}

void Teller::waitForAnyKey() {
    _console.controls().forget();
    _console.nextKey();
    _console.controls().forget();
}

void Teller::lastPages() {
    constexpr Rect kPrompt(0, 193, 320, 200);
    for (const auto &[message, clearedFrom] : {std::pair(714, 75), std::pair(724, 65), std::pair(747, 0)}) {
        _screen.message(message);
        _screen.message(kPressAnyKey);
        waitForAnyKey();
        _screen.fill(kPrompt, ega::kBlack);
        if (clearedFrom != 0)
            _screen.fill({0, clearedFrom, 320, 200}, ega::kBlack);
    }
}

void Teller::tell(int message, int seconds) {
    say(message);
    rest(seconds);
    unsay(message);
}

std::span<const MessageLine> Teller::lines(int message) const {
    return _scene.art().messages.message(size_t(message));
}

// 0x619b
void Teller::hideYellow() {
    for (const uint8_t color : {ega::kLightRed, ega::kBrown, uint8_t(8)}) {
        _console.setColor(ega::kYellow, color);
        _console.delay(2);
    }
    _console.setColor(ega::kYellow, ega::kBlack);
}

// 0x621a
void Teller::showYellow() {
    for (const uint8_t color : {uint8_t(8), ega::kBrown, ega::kLightRed}) {
        _console.setColor(ega::kYellow, color);
        _console.delay(2);
    }
    _console.setColor(ega::kYellow, ega::kYellow);
}

// 0x686c
void Teller::flashToWhite() {
    Console::Colors colors = _console.colors();
    for (size_t i = 0; i < 8; ++i)
        colors.at(i) = uint8_t(i + 8);
    _console.setColors(colors);
    _console.delay(1);
    std::fill(colors.begin() + 8, colors.end() - 1, ega::kWhite);
    colors[0] = ega::kGray;
    _console.setColors(colors);
    _console.delay(1);
    std::fill(colors.begin(), colors.begin() + 8, ega::kWhite);
    _console.setColors(colors);
}

// 0x68fd
void Teller::flashBack() {
    Console::Colors colors = _console.colors();
    colors[0] = ega::kGray;
    for (size_t i = 1; i < 8; ++i)
        colors.at(i) = uint8_t(i + 8);
    _console.setColors(colors);
    _console.delay(1);
    for (size_t i = 8; i < 15; ++i)
        colors.at(i) = uint8_t(i);
    colors[0] = 8;
    _console.setColors(colors);
    _console.delay(1);
    for (size_t i = 0; i < 8; ++i)
        colors.at(i) = uint8_t(i);
    _console.setColors(colors);
}

Surface Teller::piece(const Surface &sheet, Rect area) {
    area.clip({0, 0, sheet.w, sheet.h});
    Surface picture;
    draw::create(picture, area.width(), area.height());
    for (int y = 0; y < picture.h; ++y)
        std::copy_n(draw::at(sheet, area.left, area.top + y), picture.w, draw::at(picture, 0, y));
    return picture;
}

void Teller::figure(Painter &onto, const Surface &picture, const Surface &mask, Point at) {
    Surface shown = onto.grab({at.x, at.y, at.x + picture.w, at.y + picture.h});
    // A damaged file's may be of other sizes.
    for (int y = 0; y < std::min({shown.h, picture.h, mask.h}); ++y)
        for (int x = 0; x < std::min({shown.w, picture.w, mask.w}); ++x) {
            uint8_t &pixel = *draw::at(shown, x, y);
            pixel = uint8_t((pixel | *draw::at(mask, x, y)) ^ *draw::at(picture, x, y));
        }
    onto.picture(shown, at);
}

} // namespace reluva::paganitzu::part3
