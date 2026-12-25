// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/scene.h"

#include "audio/pc_speaker.h"
#include "common/log.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace reluva::paganitzu {

namespace {

// What the 16 colours are shown as while they fade (0x5001).
constexpr Console::Colors kDark{};
constexpr Console::Colors kDarker{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1};
constexpr Console::Colors kDim{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 4, 8};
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

Point wholeByte(Point at) {
    return {at.x & ~7, at.y};
}

} // namespace

Scene::Scene(Painter &screen, Console &console, uint32_t seed)
    : _screen(screen), _console(console), _page(screen.art()), _random(seed) {
}

Surface Scene::load(const PictureLibrary &library, std::string_view name) {
    Surface picture;
    const PictureLibrary::Entry *entry = library.find(name);
    const Error err = entry ? library.read(*entry, picture) : Error::fail("isn't in its library");
    if (err)
        log::warning("paganitzu: %s: %s", std::string(name).c_str(), err.message.c_str());
    return picture;
}

void Scene::put(const Surface &picture, Point at) {
    _screen.picture(picture, wholeByte(at));
}

void Scene::appear(Reveal way, const Surface &picture, Point at, int grain) {
    const std::vector<RevealPiece> pieces = revealPieces(way, picture.w, picture.h, grain, _random);
    const uint64_t start = _console.clock();
    const uint64_t length = uint64_t(lengthOf(way)) * audio::kPcTimerClock / 1000;
    at = wholeByte(at);
    for (size_t i = 0; i < pieces.size(); ++i) {
        const RevealPiece &piece = pieces[i];
        _screen.part(picture, piece.part, {at.x + piece.at.x, at.y + piece.at.y});
        _console.waitForClock(start + length * (i + 1) / pieces.size());
    }
}

void Scene::showPage(Rect part, Point at, int grain) {
    appear(Reveal::kScattered, _page.grab(part), at, grain);
}

void Scene::darken() {
    _console.setColors(kDark);
}

void Scene::fadeOut() {
    for (const Console::Colors &colors : {kBrightDulled, kDim, kDarker}) {
        _console.setColors(colors);
        _console.delay(1);
    }
    darken();
}

void Scene::fadeIn() {
    for (const Console::Colors &colors : {kDarker, kDim, kOnlyBrightDulled}) {
        _console.setColors(colors);
        _console.delay(1);
    }
    _console.setColors(Console::kOwnColors);
}

void Scene::startAnew() {
    fadeOut();
    _screen.clear();
}

void Scene::wait(int seconds) {
    constexpr int kTicksIn1000Seconds = 18207;
    _console.delay((seconds * kTicksIn1000Seconds + 999) / 1000);
}

} // namespace reluva::paganitzu
