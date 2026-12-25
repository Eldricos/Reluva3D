// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/scene.h"

#include "audio/pc_speaker.h"
#include "common/log.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace reluva::paganitzu {

namespace {

// What the 16 colours are shown as while they fade (0x5001).
constexpr Console::Colors kDark{};
constexpr Console::Colors kDarker{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1};
constexpr Console::Colors kDim{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 4, 8};
constexpr Console::Colors kDarkerAmongDulled{0, 1, 2, 3, 4, 5, 6, 7, 1, 1, 2, 1, 4, 5, 1, 1};
constexpr Console::Colors kDimAmongDulled{0, 1, 2, 3, 4, 5, 6, 7, 1, 1, 2, 1, 4, 5, 4, 8};
constexpr Console::Colors kBrightDulled{0, 1, 2, 3, 4, 5, 6, 7, 1, 1, 2, 3, 4, 5, 6, 7};     // on the way out
constexpr Console::Colors kOnlyBrightDulled{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 3, 4, 5, 6, 7}; // on the way in

/** How long a picture takes to appear on the PCs the game was made for, about. */
int lengthOf(Reveal way) {
    switch (way) {
    case Reveal::kSpiral:
        return 170;
    case Reveal::kFromRight:
    case Reveal::kScattered:
        break;
    }
    return 100;
}

} // namespace

Scene::Scene(Painter &screen, Console &console, uint32_t seed)
    : _screen(screen), _console(console), _page(screen.art()), _random(seed) {
}

Surface Scene::load(const PictureLibrary &library, std::string_view name) const {
    Surface picture;
    const PictureLibrary::Entry *entry = art().find(library, name);
    const Error err = entry ? library.read(*entry, picture) : Error::fail("isn't in its library");
    if (err)
        log::warning("paganitzu: %s: %s", std::string(name).c_str(), err.message.c_str());
    return picture;
}

Point Scene::placeOf(Reveal way, const Surface &picture, Point at) const {
    if (!_screen.isCga())
        return {at.x & ~7, at.y};
    // The library starts a byte early where it has to round, but for pictures of some widths that it draws or slides
    // in at once: their rows, whole bytes of eight pixels, make up sixteens.
    const bool isExact = at.x % kCgaByte == 0;
    const bool isOfSixteens = (picture.w + 7) / 8 % 2 == 0;
    const int early = isExact || (way == Reveal::kFromRight && isOfSixteens) ? 0 : kCgaByte;
    return {(at.x & ~(kCgaByte - 1)) - early, at.y};
}

void Scene::put(const Surface &picture, Point at) {
    _screen.picture(picture, placeOf(Reveal::kFromRight, picture, at));
}

void Scene::appear(Reveal way, const Surface &picture, Point at, int grain, int milliseconds) {
    const std::vector<RevealPiece> pieces = revealPieces(way, picture.w, picture.h, grain, _random);
    const uint64_t start = _console.clock();
    const uint64_t length = uint64_t(milliseconds ? milliseconds : lengthOf(way)) * audio::kPcTimerClock / 1000;
    const Point asked = at;
    at = placeOf(way, picture, at);
    const bool startsEarly = _screen.isCga() && at.x + kCgaByte <= asked.x;
    const int cutReach = way == Reveal::kScattered ? 2 * grain : grain;
    for (size_t i = 0; i < pieces.size(); ++i) {
        RevealPiece piece = pieces[i];
        // Pieces near the screen's edge begin with the byte before them instead, as seen in Part 1's story.
        if (startsEarly && way != Reveal::kFromRight && asked.x + piece.at.x + cutReach > _screen.screen().w)
            piece.part.left -= kCgaByte;
        _screen.part(picture, piece.part, {at.x + piece.at.x, at.y + piece.at.y});
        _console.waitForClock(start + length * (i + 1) / pieces.size());
    }
}

void Scene::showPage(Rect part, Point at, int grain) {
    appear(Reveal::kScattered, _page.grab(part), at, grain);
}

void Scene::turnPage() {
    std::swap(_screen.screen(), _page.screen());
}

void Scene::darken() {
    if (_screen.isCga())
        return;
    _console.setColors(kDark);
}

void Scene::fadeOut() {
    if (_screen.isCga())
        return;
    const bool keepsDark = art().part != 1;
    // Part 1's dark colours go to black with the second step, and the others' stay till the last.
    const auto step = [&](Console::Colors colors, size_t first) {
        if (keepsDark)
            std::copy_n(_console.colors().begin(), first, colors.begin());
        _console.setColors(colors);
        _console.delay(1);
    };
    step(kBrightDulled, 8);
    step(keepsDark ? kDimAmongDulled : kDim, 8);
    step(keepsDark ? kDarkerAmongDulled : kDarker, 8);
    darken();
    if (keepsDark)
        _console.delay(1);
}

void Scene::fadeIn() {
    if (_screen.isCga())
        return;
    for (const Console::Colors &colors : {kDarker, kDim, kOnlyBrightDulled}) {
        _console.setColors(colors);
        _console.delay(1);
    }
    _console.setColors(Console::kOwnColors);
    if (art().part != 1)
        _console.delay(1);
}

// 0746:43f3 in paga2.001
void Scene::wipe() {
    constexpr int kPasses = 5;
    const Surface &screen = _screen.screen();
    for (int pass = 0; pass < kPasses; ++pass) {
        for (int y = pass; y < screen.h; y += kPasses)
            _screen.fill({0, y, screen.w, y + 1}, ega::kBlack);
        _console.delay(1);
    }
}

void Scene::startAnew() {
    fadeOut();
    _screen.clear();
}

int Scene::ticksIn(int seconds) {
    constexpr int kTicksIn1000Seconds = 18207;
    return (seconds * kTicksIn1000Seconds + 999) / 1000;
}

void Scene::wait(int seconds) {
    _console.delay(ticksIn(seconds));
}

} // namespace reluva::paganitzu
