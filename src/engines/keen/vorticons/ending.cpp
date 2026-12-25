// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/ending.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/episode1_words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"

#include <string_view>
#include <vector>

namespace reluva::keen::vorticons {

namespace {

constexpr int kFlightLevel = 81; // from Mars to the earth

class Ending {
public:
    explicit Ending(Game &game) : _game(game), _console(game.console), _level(game.level(kMapLevel)) {}

    void show();

private:
    void leaveMars();
    void flyHome();
    void talk();
    void meetMothership();

    // The ship's place, and its picture there.
    void draw(int over = 0);
    void drawFor(int steps, int over);
    void move(int x, int y);
    // The moves kept in the program from `at` on, each two numbers of pixels.
    // It ends at the first whose two add up to 0, as in the original, which
    // may be before the last.
    void fly(uint16_t at, int framesEach = 0);
    void window(int left, int top, int right, int bottom);
    // Lines one after another, a letter at a time.
    void say(uint16_t at, int lines);
    void wait(int frames) { _console.frames(frames); }
    void drawWindow(int number);

    Game &_game;
    Console &_console;
    Level _level;
    int32_t _viewX = 0;
    int32_t _viewY = 0;
    int32_t _x = 0;
    int32_t _y = 0;
    int _picture = sprite::kShipRight;
};

void Ending::draw(int over) {
    Scene &scene = _game.scene;
    scene.setLevel(_level);
    scene.setView(_viewX, _viewY);
    scene.addSprite(_x, _y, _picture);
    if (over)
        scene.addSprite(_x + 6 * kPixel, _y - 14 * kPixel, over);
    scene.draw(_game.page, _console.lastStep(), Game::kTilePace);
    _console.show(_game.page);
}

void Ending::drawFor(int steps, int over) {
    for (int i = 0; i < steps; ++i) {
        _console.step();
        draw(over);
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
        draw();
        wait(framesEach);
        at = uint16_t(at + 4);
        by = program.words(at, 2);
    } while (int16_t(by[0]) + int16_t(by[1]) != 0);
}

void Ending::window(int left, int top, int right, int bottom) {
    _game.windows.drawAt(left, top, right, bottom);
    _game.windows.show();
}

void Ending::say(uint16_t at, int lines) {
    constexpr int kFrames = 6;
    for (const char c : _game.data.program.strings(at, lines)) {
        _game.windows.print(std::string_view(&c, 1));
        _game.windows.show();
        wait(kFrames);
    }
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
    _viewX = 3 * kTile;
    _viewY = 35 * kTile;
    _x = 13 * kTile;
    _y = 39 * kTile;
    _picture = sprite::kMapLeft;
    _console.clearKeys();
    _console.step();
    draw();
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
    _level = _game.level(kFlightLevel);
    _viewX = 0;
    _viewY = 0;
    _x = 0x6400;
    _y = 5 * kTile;
    _picture = sprite::kShipRight;
    _console.step();
    // The ship isn't there until it moves.
    Scene &scene = _game.scene;
    scene.setLevel(_level);
    scene.setView(_viewX, _viewY);
    scene.draw(_game.page, _console.lastStep(), Game::kTilePace);
    _console.show(_game.page);
    _console.fadeIn();
    fly(kStart, 4);
    for (int i = 0; i < 20; ++i) {
        _console.step();
        move(3, 1);
        draw();
    }
    for (int i = 0; i < 200; ++i) {
        _console.step();
        _viewX += 3 * kPixel;
        _viewY += kPixel;
        move(3, 1);
        draw();
    }
    for (int i = 0; i < 60; ++i) {
        _console.step();
        move(0, 1);
        if (i < 20)
            _viewY += 3 * kPixel;
        draw();
    }
    // Something is forgotten: back a little, and then on again.
    wait(20);
    drawFor(30, sprite::kQuestion);
    _picture = sprite::kShipLeft;
    for (int i = 0; i < 50; ++i) {
        _console.step();
        move(-2, 0);
        draw();
    }
    drawFor(30, sprite::kExclamation);
    _picture = sprite::kShipRight;
    fly(kLanding);
    wait(60);
    _console.fadeOut();
}

void Ending::talk() {
    Windows &windows = _game.windows;
    const auto close = [&] {
        windows.close();
        windows.show();
    };
    const auto speak = [&](int right, int bottom, uint16_t at, int lines) {
        window(4, 15, right, bottom);
        say(at, lines);
    };
    _game.showScreen("FINALE");
    window(4, 15, 27, 19);
    _console.fadeIn();
    say(words::kHome, 3);
    wait(120);
    close();
    wait(60);
    drawWindow(picture::kWindowLit);
    wait(120);
    drawWindow(picture::kWindowDark);
    wait(300);
    speak(27, 19, words::kParentsLook, 3);
    wait(180);
    close();
    wait(60);
    drawWindow(picture::kWindowLit);
    speak(27, 20, words::kParentsFind, 1);
    windows.print(_game.data.program.strings(words::kParentsShout, 3));
    windows.show();
    wait(240);
    close();
    speak(27, 18, words::kKeep, 2);
    wait(180);
    close();
    speak(29, 19, words::kTalkLater, 3);
    wait(180);
    close();
    speak(27, 17, words::kGoodnight, 1);
    wait(180);
    speak(27, 17, words::kGoodnightToo, 1);
    wait(180);
    close();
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
    draw();
    _console.fadeIn();
    wait(30);
    fly(kAway);
    _picture = sprite::kShipRight;
    _console.step();
    draw();
    wait(60);
    window(12, 3, 32, 5);
    say(words::kToBeContinued, 1);
    wait(400);
    _viewX &= ~(kTile - 1);
    draw();
    _console.play(sound::kLivesLeft);
    readText(_game, "ENDTEXT", 0, 22);
}

} // namespace

// (0x818c)
void showEnding(Game &game) {
    Ending(game).show();
    // What's drawn after this is over the last view, but not in a level that's gone.
    game.scene.setLevel(game.level(kFlightLevel));
}

} // namespace reluva::keen::vorticons
