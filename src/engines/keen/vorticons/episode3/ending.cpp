// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How episode 3 ends. See docs/engines/keen/systems/vorticons-screen.md.

#include "engines/keen/vorticons/episode3/ending.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/cutscene.h"
#include "engines/keen/vorticons/episode3/art.h"
#include "engines/keen/vorticons/episode3/words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/movement.h"
#include "engines/keen/vorticons/objects.h"

#include <array>

namespace reluva::keen::vorticons::episode3 {

namespace {

constexpr int kAwardLevel = 81; // the Vorticons, before whom Keen stands
constexpr int kReadFrames = 120;

class Ending : public Cutscene {
public:
    Ending(Game &game, Level &level) : Cutscene(game, level) {}

    void show();

private:
    void enterAward();
    void talk();
    void flash();
    void setTile(int x, int y, uint16_t tile);
};

void Ending::enterAward() {
    enter(kAwardLevel);
    _viewX = View::kEdge;
    _viewY = View::kEdge;
}

void Ending::setTile(int x, int y, uint16_t tile) {
    if (const size_t at = size_t(y * _level.width + x); at < _level.tiles.size())
        _level.tiles[at] = tile;
}

void Ending::talk() {
    for (const words::Lines &lines : words::kThanks) {
        window(4, 18, 43, 19 + lines.count);
        say(lines.at, lines.count);
        wait(kReadFrames);
        draw();
    }
    window(17, 18, 30, 20);
    say(words::kThankYou.at, words::kThankYou.count);
    wait(kReadFrames);
}

// The crowd's cameras (0x5a08). The original draws on two pages in turn, and
// only one has the last window: it's gone while a camera flashes, and there
// again after.
void Ending::flash() {
    struct Camera {
        int x;
        int y;
        bool left;
        int frames; // until the next
    };
    constexpr std::array<Camera, 5> kCameras = {
        {{19, 5, true, 20}, {3, 8, false, 10}, {5, 8, false, 5}, {20, 5, true, 10}, {8, 8, false, 15}}};
    const Page thanked = _game.page;
    for (const Camera &camera : kCameras) {
        setTile(camera.x, camera.y, camera.left ? tile::kCameraLeft : tile::kCameraRight);
        draw();
        _console.setLight(Light::kFlash);
        _console.play(sound::kSwitch);
        _console.waitForSound();
        wait(2);
        _console.setLight(Light::kNormal);
        setTile(camera.x, camera.y, camera.left ? tile::kNoCameraLeft : tile::kNoCameraRight);
        _game.page = thanked;
        _console.show(_game.page);
        wait(camera.frames);
    }
}

// (0x5a4f)
void Ending::show() {
    enterAward();
    _game.step();
    addSprite(0xe000, 0x6000, sprite::kAwarded);
    addSprite(0xf800, 0x6800, sprite::kWalkRight);
    draw();
    _console.fadeIn();
    talk();
    flash();
    wait(kReadFrames);
    _console.fadeOut();
    straighten();
    draw();
    _game.showScreen("FINALE");
    _console.fadeIn();
    enterAward();
    wait(400);
    window(18, 20, 29, 24);
    say(words::kTheEnd, 1);
    _game.windows.print(_game.data.program.string(words::kBeforeCursor));
    _console.clearKeys();
    _game.windows.waitForKey();
    straighten();
    draw();
    drawText(_game, "ENDTEXT", 0, 22);
    _console.play(sound::kLivesLeft);
    _console.waitForSound();
    _console.play(sound::kMortimer);
    readText(_game, "ENDTEXT", 0, 22);
}

} // namespace

void showEnding(Game &game, Level &level) {
    Ending(game, level).show();
}

} // namespace reluva::keen::vorticons::episode3
