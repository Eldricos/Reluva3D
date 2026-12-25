// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/cutscene.h"

#include "engines/keen/vorticons/game.h"

#include <string_view>

namespace reluva::keen::vorticons {

Cutscene::Cutscene(Game &game, Level &level) : _game(game), _console(game.console), _level(level) {
}

void Cutscene::enter(int number) {
    _level = _game.level(number);
    _viewX = 0;
    _viewY = 0;
}

void Cutscene::draw() {
    Scene &scene = _game.scene;
    scene.setLevel(_level);
    scene.setView(_viewX, _viewY);
    scene.draw(_game.page, _console.lastStep(), Game::kTilePace);
    _console.show(_game.page);
}

void Cutscene::addSprite(int32_t x, int32_t y, int number) {
    // What's in front of it depends on both.
    _game.scene.setLevel(_level);
    _game.scene.setView(_viewX, _viewY);
    _game.scene.addSprite(x, y, number);
}

void Cutscene::wait(int frames) {
    _console.frames(frames);
}

bool Cutscene::skipped() {
    if (_console.keyWaiting() != '\x1b')
        return false;
    _console.takeKey();
    return true;
}

void Cutscene::window(int left, int top, int right, int bottom) {
    _game.windows.drawAt(left, top, right, bottom);
    _game.windows.show();
}

void Cutscene::closeWindow() {
    _game.windows.close();
    _game.windows.show();
}

void Cutscene::say(uint16_t at, int lines) {
    constexpr int kFrames = 6;
    for (const char c : _game.data.program.strings(at, lines)) {
        _game.windows.print(std::string_view(&c, 1));
        _game.windows.show();
        wait(kFrames);
    }
}

void Cutscene::straighten() {
    _viewX &= ~(kTile - 1);
}

} // namespace reluva::keen::vorticons
