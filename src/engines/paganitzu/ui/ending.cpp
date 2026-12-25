// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/ending.h"

#include "common/random.h"
#include "engines/paganitzu/ui/boxes.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace reluva::paganitzu {

namespace {

// What the sphere is drawn in: it glows by these being shown as others.
constexpr int kSphereDim = 2;
constexpr int kSphereMiddle = 3;
constexpr int kSphereBright = 13;
constexpr int kStarColor = 10;

constexpr Point kPillarAt(128, 156);
constexpr int kSphereX = 102; // over the pillar

constexpr int kSeenMs = 17; // for what's gone at once in the original to be seen at all

// 0755:2154 and 0755:224e: a flash, a tick's wait and thunder.
constexpr std::string_view kLightning = "f.f.f.f.f.ffft.f.f.f.fffft";
constexpr std::string_view kLongLightning = "ff.f.f.f.f.ffft.f.f.f.f.fffft";

} // namespace

Ending::Ending(Scene &scene) : _scene(scene), _console(scene.console()), _screen(scene.screen()) {
    const PictureLibrary &library = scene.art().ending;
    _sphere = {Scene::load(library, "OMI1.PCC"), Scene::load(library, "OMI2.PCC"), Scene::load(library, "OMI3.PCC")};
}

void Ending::play() {
    do
        tell();
    while (askAgain());
}

// 0755:018e
void Ending::tell() {
    _screen.clear();
    _scene.darken();
    still("AL_NORM.PCC", {112, 0});
    sayFor(126, 8);
    still("PILLAR1.PCC", {105, 110});
    sayFor(129, 8);
    still("AL_HAPPY.PCC", {97, 0});
    sayFor(131, 9);
    unsay(131);
    sayFor(136, 9);
    unsay(136);
    sayFor(143, 4);
    lightning(kLightning);
    still("AL_NORM.PCC", {112, 0});
    sayFor(145, 2);
    lightning(kLongLightning);
    sayFor(146, 2);
    lightning(kLightning);
    sayFor(148, 2);
    lightning(kLongLightning);
    lightning(kLightning);
    still("PILLAR2.PCC", kPillarAt);
    sphereRises();
    sphereFrees();
    sphereTalks();
    sphereFades();
    still("AL_POOR.PCC", {97, 0});
    sayFor(200, 10);
    still("AL_MAD.PCC", {112, 0});
    sayFor(205, 10);
    lightning(kLightning);
    _scene.wait(2);
    _screen.clear();
}

bool Ending::askAgain() {
    constexpr Rect kBox(59, 50, 260, 151);
    for (const int message : {211, 216}) {
        openBox(_screen, _console, kBox);
        sayFor(message, 9);
    }
    openBox(_screen, _console, kBox);
    say(223);
    _console.setTyping(true);
    std::optional<bool> again;
    while (!again && !_console.isLeaving()) {
        const char answer = _console.controls().takeCharacter().value_or(0);
        if (answer == 'y' || answer == 'Y' || _console.controls().take(Command::kSelect))
            again = true;
        if (answer == 'n' || answer == 'N' || answer == '\x1b' || _console.controls().take(Command::kBack))
            again = false;
        _console.pause(1);
    }
    _console.setTyping(false);
    return again.value_or(false);
}

/** The next picture, alone on the screen. */
void Ending::still(std::string_view picture, Point at) {
    _scene.startAnew();
    _scene.put(Scene::load(_scene.art().ending, picture), at);
    _scene.fadeIn();
}

/** Letter by letter, a tick for each that isn't a digit or sign (0x4a52); erasing takes as long. */
void Ending::write(int message, bool erases) {
    for (const MessageLine &line : _scene.art().messages.message(size_t(message))) {
        Point pen(line.x, line.y);
        for (const char letter : line.text) {
            _screen.write(std::string(1, letter), pen, erases ? ega::kBlack : uint8_t(line.egaColor));
            if (letter >= 'A' && letter <= 'Z')
                _console.delay(1);
        }
    }
}

void Ending::sayFor(int message, int seconds) {
    say(message);
    _scene.wait(seconds);
}

// 0755:0d11
void Ending::sphereRises() {
    constexpr Point kRestsAt(100, 45);
    constexpr int kTopY = 45;
    _speed = 1;
    _pull = 1;
    _at = {kSphereX, 35};
    _stars = {};
    setSphereColors(0, 0, 0);
    _console.setColor(kStarColor, ega::kWhite);
    _scene.put(_sphere[0], kRestsAt);
    setSphereColors(0, 0, 8);
    _console.delay(1);
    setSphereColors(4, 6, 7);
    _console.delay(1);
    setSphereColors(12, 14, 15);
    _console.delay(1);
    for (int i = 0; i < 20; ++i)
        hover();
    say(149);
    for (int i = 0; i < 50; ++i)
        hover();
    unsay(149);
    say(152);
    for (int i = 0; i < 40; ++i)
        hover();
    while (_at.y > kTopY && !_console.isLeaving())
        for (int i = 0; i < 41; ++i)
            hover();
    unsay(152);
    eraseStars();
}

/** The pillar sinks into the ground while the sphere rises, and then the sphere comes nearer (0755:0f46). */
void Ending::sphereFrees() {
    constexpr int kGround = 189;
    constexpr int kNearestX = 173;
    const Surface pillar = Scene::load(_scene.art().ending, "PILLAR2.PCC");
    for (int y = kPillarAt.y; y <= kGround; ++y) {
        _screen.fill({140, y - 1, 171, y + 1}, ega::kBlack);
        if (y < kGround)
            _scene.put(pillar, {kPillarAt.x, y + 1});
        _at.y = std::max(_at.y - 1, 0);
        drift();
        if (y > 169)
            _console.setColor(ega::kLightBlue, ega::kBlue);
        if (y > 179)
            _console.setColor(ega::kBlue, ega::kBlack);
        if (y == kGround)
            _console.setColor(ega::kLightBlue, ega::kBlack);
    }
    _screen.fill({0, kPillarAt.y, 320, 200}, ega::kBlack);
    _console.setColor(ega::kBlue, ega::kBlue);
    _console.setColor(ega::kLightBlue, ega::kLightBlue);
    for (; _at.x <= kNearestX; _at.x += 4)
        drift();
}

// 0755:10e1
void Ending::sphereTalks() {
    constexpr Point kAlAt(32, 0);
    /** Al's colours, and what each is shown as for a move at a time. */
    constexpr std::array<int, 5> kAlsColors{4, 6, 7, 8, 12};
    constexpr std::array<std::array<int, 5>, 5> kLights{
        {{0, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 4, 0, 0, 0}, {0, 6, 8, 0, 4}, {4, 6, 7, 8, 12}}};
    for (size_t light = 0; light < kLights.size(); ++light) {
        for (size_t i = 0; i < kAlsColors.size(); ++i)
            _console.setColor(kAlsColors.at(i), kLights.at(light).at(i));
        if (light == 0)
            _scene.put(Scene::load(_scene.art().ending, "AL_DUMB.PCC"), kAlAt);
        drift();
    }
    speak(154, 80);
    speak(165, 80);
    speak(172, 40);
    speak(173, 80);
    speak(185, 30);
    lightning(kLightning);
    _scene.put(Scene::load(_scene.art().ending, "AL_HURT.PCC"), kAlAt);
    say(188);
    lightning(kLongLightning);
    lightning(kLightning);
    unsay(188);
    speak(189, 79);
}

// 0755:1576
void Ending::sphereFades() {
    constexpr Rect kSpheresSide(193, 0, 320, 200);
    setSphereColors(12, 14, 15);
    _console.delay(1);
    setSphereColors(4, 6, 7);
    _console.delay(1);
    setSphereColors(4, 6, 8);
    _console.delay(1);
    setSphereColors(0, 0, 0);
    _screen.fill(kSpheresSide, ega::kBlack);
}

/** One move of the sphere's up and down over the pillar, whose top it lights (0755:1ca3). */
void Ending::hover() {
    constexpr Rect kPillarTop(135, 161, 182, 163);
    constexpr int kMiddle = 159;
    constexpr int kFastest = 3;
    _at.y += _speed;
    nextFrame();
    moveSphere();
    _speed += _pull;
    _screen.fill(kPillarTop, ega::kBlack);
    const int spread = _at.y / 5;
    _screen.fill({kMiddle - 8 - spread, 161, kMiddle + 9 + spread, 162}, ega::kLightBlue);
    _screen.fill({kMiddle - 9 - spread, 162, kMiddle + 10 + spread, 163}, ega::kLightBlue);
    if (_speed > kFastest || _speed < -kFastest)
        _pull = -_pull;
    scatterStars({100, 30, 220, 130});
}

/** One move of the sphere where it is, away from the pillar (0755:1bc7). */
void Ending::drift() {
    scatterStars({_at.x, _at.y + 10, _at.x + 110, _at.y + 90});
    nextFrame();
    moveSphere();
}

void Ending::speak(int message, int moves) {
    say(message);
    for (int i = 0; i < moves; ++i)
        drift();
    unsay(message);
}

void Ending::nextFrame() {
    _frame = _frame % 4 + 1;
}

/** Draws the sphere, which glows till the next tick (0755:1ebb). */
void Ending::moveSphere() {
    constexpr std::array<size_t, 4> kPictures{0, 1, 2, 1};
    eraseStars();
    _scene.put(_sphere.at(kPictures.at(size_t(_frame - 1))), _at);
    const uint64_t now = _console.clock();
    const uint64_t next = (_console.tick() + 1) * Console::kTickClocks;
    setSphereColors(4, 6, 7);
    _console.waitForClock(now + (next - now) / 2);
    setSphereColors(12, 14, 15);
    _console.waitForClock(next);
}

void Ending::scatterStars(Rect area) {
    for (Point &star : _stars) {
        star.x = area.left + int(random::below(_scene.random(), uint32_t(area.width())));
        star.y = area.top + int(random::below(_scene.random(), uint32_t(area.height())));
        _screen.star(star, kStarColor);
    }
    _console.pause(kSeenMs);
}

void Ending::eraseStars() {
    for (const Point star : _stars)
        _screen.star(star, ega::kBlack);
}

void Ending::setSphereColors(int dim, int middle, int bright) {
    _console.setColor(kSphereDim, dim);
    _console.setColor(kSphereMiddle, middle);
    _console.setColor(kSphereBright, bright);
}

void Ending::lightning(std::string_view pattern) {
    for (const char part : pattern) {
        if (part == 'f')
            flash();
        else if (part == 't')
            thunder();
        else
            _console.delay(1);
    }
}

/** The background is white for as long as the crackle holds the program (0755:234b). */
void Ending::flash() {
    constexpr int kCrackles = 10;
    std::array<Beep, size_t(kCrackles) * 2> beeps;
    for (size_t i = 0; i < beeps.size(); ++i)
        beeps.at(i) = {(i % 2 ? 350 : 140) + int(random::below(_scene.random(), 100)), 0.05f};
    _console.setColor(ega::kBlack, ega::kWhite);
    _console.pause(kSeenMs);
    _console.play(beeps);
    _console.setColor(ega::kBlack, ega::kBlack);
}

// 0755:2455
void Ending::thunder() {
    constexpr int kRumbles = 75;
    std::array<Beep, size_t(kRumbles) * 2> beeps;
    for (size_t i = 0; i < beeps.size(); ++i)
        beeps.at(i) = i % 2 ? Beep{100 + int(random::below(_scene.random(), 100)), 0.05f}
                            : Beep{40 + int(random::below(_scene.random(), 5)), 0.05f};
    _console.play(beeps);
}

} // namespace reluva::paganitzu
