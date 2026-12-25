// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/episode1/ending.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/cutscene.h"
#include "engines/keen/vorticons/episode1/art.h"
#include "engines/keen/vorticons/episode1/words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"

#include <vector>

namespace reluva::keen::vorticons::episode1 {

namespace {

constexpr int kFlightLevel = 81; // from Mars to the earth

class Ending : public Cutscene {
public:
    Ending(Game &game, Level &level) : Cutscene(game, level) {}

    void show();

private:
    void leaveMars();
    void flyHome();
    void talk();
    void meetMothership();

    // The ship's place, and its picture there, with something over it.
    void drawShip(int over = 0);
    void drawFor(int steps, int over);
    void move(int x, int y);
    // The moves kept in the program from `at` on, each two numbers of pixels.
    // It ends at the first whose two add up to 0, as in the original, which
    // may be before the last.
    void fly(uint16_t at, int framesEach = 0);
    void drawWindow(int number);

    int32_t _x = 0;
    int32_t _y = 0;
    int _picture = sprite::kShipRight;
};

void Ending::drawShip(int over) {
    addSprite(_x, _y, _picture);
    if (over)
        addSprite(_x + 6 * kPixel, _y - 14 * kPixel, over);
    draw();
}

void Ending::drawFor(int steps, int over) {
    for (int i = 0; i < steps; ++i) {
        _console.step();
        drawShip(over);
    }
}

void Ending::move(int x, int y) {
    _x += x * kPixel;
    _y += y * kPixel;
}

void Ending::fly(uint16_t at, int framesEach) {
    const Program &program = _game.data.program;
    std::vector<uint16_t> by = program.words(at, 2);
    do {
        _console.step();
        move(int16_t(by[0]), int16_t(by[1]));
        drawShip();
        wait(framesEach);
        at = uint16_t(at + 4);
        by = program.words(at, 2);
    } while (int16_t(by[0]) + int16_t(by[1]) != 0);
}

void Ending::drawWindow(int number) {
    _game.page.drawAt(_game.data.graphics.pictures[size_t(number)].picture, 14, 0);
    _game.windows.show();
    _console.play(sound::kSwitch);
}

void Ending::show() {
    leaveMars();
    flyHome();
    talk();
    meetMothership();
}

void Ending::leaveMars() {
    enter(kMapLevel);
    _viewX = 3 * kTile;
    _viewY = 35 * kTile;
    _x = 13 * kTile;
    _y = 39 * kTile;
    _picture = sprite::kMapLeft;
    _console.clearKeys();
    _console.step();
    drawShip();
    wait(300);
    window(5, 15, 42, 20);
    _console.fadeIn();
    say(words::kReturns, 4);
    wait(240);
    _console.fadeOut();
}

void Ending::flyHome() {
    constexpr uint16_t kStart = 0x292e;
    constexpr uint16_t kLanding = 0x2a16;
    enter(kFlightLevel);
    _x = 0x6400;
    _y = 5 * kTile;
    _picture = sprite::kShipRight;
    _console.step();
    // The ship isn't there until it moves.
    draw();
    _console.fadeIn();
    fly(kStart, 4);
    for (int i = 0; i < 20; ++i) {
        _console.step();
        move(3, 1);
        drawShip();
    }
    for (int i = 0; i < 200; ++i) {
        _console.step();
        _viewX += 3 * kPixel;
        _viewY += kPixel;
        move(3, 1);
        drawShip();
    }
    for (int i = 0; i < 60; ++i) {
        _console.step();
        move(0, 1);
        if (i < 20)
            _viewY += 3 * kPixel;
        drawShip();
    }
    // Something is forgotten: back a little, and then on again.
    wait(20);
    drawFor(30, sprite::kQuestion);
    _picture = sprite::kShipLeft;
    for (int i = 0; i < 50; ++i) {
        _console.step();
        move(-2, 0);
        drawShip();
    }
    drawFor(30, sprite::kExclamation);
    _picture = sprite::kShipRight;
    fly(kLanding);
    wait(60);
    _console.fadeOut();
}

void Ending::talk() {
    Windows &windows = _game.windows;
    const auto speak = [&](int right, int bottom, uint16_t at, int lines) {
        window(4, 15, right, bottom);
        say(at, lines);
    };
    _game.showScreen("FINALE");
    window(4, 15, 27, 19);
    _console.fadeIn();
    say(words::kHome, 3);
    wait(120);
    closeWindow();
    wait(60);
    drawWindow(picture::kWindowLit);
    wait(120);
    drawWindow(picture::kWindowDark);
    wait(300);
    speak(27, 19, words::kParentsLook, 3);
    wait(180);
    closeWindow();
    wait(60);
    drawWindow(picture::kWindowLit);
    speak(27, 20, words::kParentsFind, 1);
    windows.print(_game.data.program.strings(words::kParentsShout, 3));
    windows.show();
    wait(240);
    closeWindow();
    speak(27, 18, words::kKeep, 2);
    wait(180);
    closeWindow();
    speak(29, 19, words::kTalkLater, 3);
    wait(180);
    closeWindow();
    speak(27, 17, words::kGoodnight, 1);
    wait(180);
    speak(27, 17, words::kGoodnightToo, 1);
    wait(180);
    closeWindow();
    wait(60);
    drawWindow(picture::kWindowDark);
    wait(300);
    _game.page.drawAt(_game.data.graphics.pictures[picture::kWindowLit].picture, 14, 0);
    window(4, 15, 29, 21);
    _console.play(sound::kSwitch);
    say(words::kNoSleep, 5);
    wait(300);
    _console.fadeOut();
}

void Ending::meetMothership() {
    constexpr uint16_t kAway = 0x296a;
    _picture = sprite::kShipLeft;
    _console.step();
    drawShip();
    _console.fadeIn();
    wait(30);
    fly(kAway);
    _picture = sprite::kShipRight;
    _console.step();
    drawShip();
    wait(60);
    window(12, 3, 32, 5);
    say(words::kToBeContinued, 1);
    wait(400);
    straighten();
    drawShip();
    _console.play(sound::kLivesLeft);
    readText(_game, "ENDTEXT", 0, 22);
}

} // namespace

// (0x818c)
void showEnding(Game &game, Level &level) {
    Ending(game, level).show();
}

} // namespace reluva::keen::vorticons::episode1
