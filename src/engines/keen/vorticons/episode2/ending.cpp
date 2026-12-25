// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How episode 2 ends, well or badly. See
// docs/engines/keen/systems/vorticons-screen.md.

#include "engines/keen/vorticons/episode2/ending.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/cutscene.h"
#include "engines/keen/vorticons/episode2/art.h"
#include "engines/keen/vorticons/episode2/words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"

#include <vector>

namespace reluva::keen::vorticons::episode2 {

namespace {

constexpr int kSpaceLevel = 81; // the mothership, and the earth

class Ending : public Cutscene {
public:
    Ending(Game &game, Level &level) : Cutscene(game, level) {}

    void show();

private:
    // False if the player wants to see no more.
    bool flyHome();
    void limpBack();
    void talk();
    void speak(int right, int top, int bottom, uint16_t at, int lines);
};

void Ending::show() {
    if (!flyHome())
        return;
    limpBack();
    talk();
}

bool Ending::flyHome() {
    constexpr int32_t kX = 7 * kTile;
    constexpr int32_t kY = 3 * kTile;
    constexpr int kSteps = 0x78;
    enter(kSpaceLevel);
    _console.step();
    addSprite(kX, kY, sprite::kShip);
    draw();
    window(4, 17, 36, 24);
    _console.fadeIn();
    say(words::kHeadsHome, 6);
    wait(300);
    // Without the ship, until its first step.
    draw();
    for (int i = 0; i <= kSteps; ++i) {
        if (skipped())
            return false;
        _console.step();
        _viewX = i * 0x28800 / kSteps;
        _viewY = i * 0x13800 / kSteps;
        addSprite(kX + _viewX, kY + _viewY, sprite::kShip);
        draw();
    }
    wait(120);
    _console.fadeOut();
    return true;
}

void Ending::limpBack() {
    constexpr int kSteps = 0x78;
    _console.step();
    _viewX = 0;
    _viewY = 12 * kTile;
    int32_t x = 10 * kTile;
    int32_t y = 17 * kTile;
    addSprite(x, y, sprite::kMothership);
    draw();
    window(4, 17, 36, 24);
    _console.fadeIn();
    say(words::kLimpsBack, 5);
    wait(120);
    for (int i = 0; i < kSteps; ++i) {
        _console.step();
        x -= kPixel;
        y -= kPixel;
        addSprite(x, y, sprite::kMothership);
        draw();
    }
    _console.fadeOut();
    straighten();
}

void Ending::speak(int right, int top, int bottom, uint16_t at, int lines) {
    window(4, top, right, bottom);
    say(at, lines);
    wait(120);
    closeWindow();
}

void Ending::talk() {
    _game.showScreen("FINALE");
    _console.fadeIn();
    speak(29, 18, 22, words::kWakeUp, 3);
    speak(29, 16, 24, words::kWonderful, 7);
    speak(29, 18, 23, words::kBreakfast, 4);
    speak(16, 18, 20, words::kOkMom, 1);
    window(12, 3, 32, 5);
    say(words::kToBeContinued, 1);
    wait(400);
    enter(kSpaceLevel);
    _viewY = 12 * kTile;
    draw();
    drawText(_game, "ENDTEXT", 0, 22);
    _console.play(sound::kLivesLeft);
    _console.waitForSound();
    readText(_game, "ENDTEXT", 0, 22);
}

// (0x4bb3)
class Explosion : public Cutscene {
public:
    Explosion(Game &game, Level &level) : Cutscene(game, level) {}

    void show();

private:
    // The beam from the mothership to the earth. False if the player wants to see no more.
    bool shoot();
    void explode();
    // Four sprites, so far from the earth's middle to each side.
    void addCorners(int32_t across, int32_t down, int number);
};

void Explosion::show() {
    constexpr int kFrames = 120;
    enter(kSpaceLevel);
    _console.step();
    draw();
    _console.fadeIn();
    wait(kFrames);
    if (shoot())
        explode();
}

bool Explosion::shoot() {
    constexpr int kSteps = 20;
    _console.play(sound::kTankShoots);
    for (int i = 0; i <= kSteps; ++i) {
        if (skipped())
            return false;
        _console.step();
        _viewX = i * 0x29000 / kSteps;
        _viewY = i * 0x11000 / kSteps;
        addSprite(_viewX + 6 * kTile, _viewY + 5 * kTile, sprite::kBeam + i % 2);
        draw();
    }
    return true;
}

// Where the earth is on the level.
constexpr int kEarthColumn = 47;
constexpr int kEarthRow = 22;
constexpr int kEarthTiles = 3; // across and down

void Explosion::addCorners(int32_t across, int32_t down, int number) {
    constexpr int32_t kX = kEarthColumn * kTile;
    constexpr int32_t kY = kEarthRow * kTile;
    for (const int32_t y : {kY - down, kY + down + kTile})
        for (const int32_t x : {kX - across, kX + across + kTile})
            addSprite(x, y, number);
}

void Explosion::explode() {
    constexpr int kSteps = 60;
    constexpr int kFrames = 3;
    constexpr int kRingStep = 15; // the one that the ring starts at
    constexpr int kCloudStep = 20;
    // Lists in the program: each blast's column and row, in half tiles from
    // the earth's; when it starts; and the pictures of one, up to the first
    // that's below 0.
    constexpr size_t kBlasts = 9;
    const Program &program = _game.data.program;
    const std::vector<uint16_t> columns = program.words(0x27f4, kBlasts);
    const std::vector<uint16_t> rows = program.words(0x2806, kBlasts);
    const std::vector<uint16_t> starts = program.words(0x2818, kBlasts);
    const std::vector<uint16_t> pictures = program.words(0x2756, kSteps);
    _console.play(sound::kExplosion);
    for (int step = 0; step < kSteps; ++step) {
        _console.step();
        const int turn = step / 2 % 4;
        if (step == kCloudStep)
            for (int row = 0; row < kEarthTiles; ++row)
                for (int column = 0; column < kEarthTiles; ++column)
                    if (const size_t at = size_t((kEarthRow + row) * _level.width + kEarthColumn + column);
                        at < _level.tiles.size())
                        _level.tiles[at] = tile::kSpace;
        if (step >= kRingStep) {
            const int32_t out = (step - kRingStep) * 10 * kPixel;
            addCorners(out / 2, out, sprite::kRing + turn);
            addCorners(out, out / 2, sprite::kRing + turn);
        }
        if (step >= kCloudStep) {
            const int32_t out = (step - kCloudStep) * 8 * kPixel;
            addCorners(out, out, sprite::kCloud + turn);
        }
        for (size_t i = 0; i < kBlasts; ++i) {
            const int since = step - int16_t(starts[i]);
            if (since < 0 || int16_t(pictures[size_t(since)]) < 0)
                continue;
            addSprite((int16_t(columns[i]) + 2 * kEarthColumn) * kTile / 2,
                      (int16_t(rows[i]) + 2 * kEarthRow) * kTile / 2,
                      sprite::kBlast + int16_t(pictures[size_t(since)]));
        }
        draw();
        wait(kFrames);
    }
}

} // namespace

// (0x5179)
void showEnding(Game &game, Level &level) {
    Ending(game, level).show();
}

void explodeEarth(Game &game, Level &level) {
    Explosion(game, level).show();
}

} // namespace reluva::keen::vorticons::episode2
