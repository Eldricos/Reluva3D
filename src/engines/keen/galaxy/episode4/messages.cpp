// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/episode4/messages.h"

#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/episode4/numbers.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/world.h"

#include <string>

namespace reluva::keen::galaxy::episode4 {

namespace {

// Who speaks, by the chunks of their pictures.
constexpr size_t kCouncil = 0x6e;
constexpr size_t kKeen = 0x6f;
constexpr size_t kKeenThumb = 0x70;
constexpr size_t kKeenMoaning = 0x71;
constexpr size_t kPrincess = 0x72;

constexpr int kPictureWidth = 0x30;

// How long each is shown at least, in the monitor's pictures.
constexpr int kLong = 60;
constexpr int kShort = 30;

// Has somebody else in the window, at its left, and leaves the rest for words.
Canvas openFor(Game &game, size_t speaker) {
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(26, 8);
    Canvas::Area area = canvas.area();
    canvas.picture(speaker, area.left, area.top);
    area.left += kPictureWidth;
    area.width -= kPictureWidth;
    canvas.setArea(area);
    canvas.setY(area.top + 6);
    return canvas;
}

// The same with Keen, at its right.
Canvas openForKeen(Game &game) {
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(26, 8);
    Canvas::Area area = canvas.area();
    area.width -= kPictureWidth;
    canvas.picture(kKeen, area.left + area.width, area.top);
    canvas.setArea(area);
    canvas.setY(area.top + 12);
    return canvas;
}

void keenSays(Game &game, const std::string &text, int frames = kShort) {
    Canvas canvas = openForKeen(game);
    canvas.printCentred(text);
    canvas.showAndWait(frames);
}

// The same, and he puts his thumb up.
void keenSaysGladly(Game &game, const std::string &text) {
    Canvas canvas = openForKeen(game);
    canvas.printCentred(text);
    canvas.showAndWait(kShort);
    canvas.picture(kKeenThumb, canvas.area().left + canvas.area().width, canvas.area().top);
    canvas.showAndWait(kShort);
}

} // namespace

void hearPrincess(Game &game) {
    constexpr int kSound = 0x2d;
    constexpr int kHintLevel = 7;
    Console &console = game.console;
    const Program &program = game.data.program;
    const bool first = game.progress.level == kHintLevel;
    console.waitForSound();
    console.stopSong();
    Canvas canvas = openFor(game, kPrincess);
    canvas.printCentred(program.text(0x1bb5));
    canvas.printCentred(program.textAt(first ? 0x19d4 : 0x19d6));
    canvas.show();
    console.play(kSound);
    canvas.showAndWait(kLong);
    keenSaysGladly(game, program.textAt(first ? 0x19d8 : 0x19da));
    console.startSong(program.levelSong(game.progress.level));
    game.world->scoreBox.own.fill(-1);
}

void meetJanitor(Game &game) {
    Console &console = game.console;
    const Program &program = game.data.program;
    console.waitForSound();
    console.startSong(kCouncilSong);
    // By their places in the whole program.
    const auto janitorSays = [&](size_t text) {
        Canvas canvas = openFor(game, kCouncil);
        canvas.printCentred(program.textInImage(text));
        canvas.showAndWait(kLong);
    };
    janitorSays(0x1f580);
    janitorSays(0x1f5e0);
    keenSays(game, program.textInImage(0x1f630), kLong);
    janitorSays(0x1f650);
    Canvas canvas = openForKeen(game);
    canvas.picture(kKeenMoaning, canvas.area().left + canvas.area().width + 8, canvas.area().top + 0x18);
    canvas.showAndWait(kShort);
    console.startSong(program.levelSong(game.progress.level));
    game.world->showAgain();
}

void thankKeen(Game &game) {
    constexpr int kUnderWater = 17;
    Console &console = game.console;
    const Program &program = game.data.program;
    console.waitForSound();
    console.startSong(kCouncilSong);
    Canvas canvas = openFor(game, kCouncil);
    canvas.printCentred(program.text(game.lastDone == kUnderWater ? 0x1d43 : 0x1da7));
    canvas.showAndWait(kLong);
    keenSaysGladly(game, program.textAt(size_t(0x19dc + 2 * game.progress.rescued)));
    ++game.progress.rescued;
    console.stopSong();
}

void sayGameOver(Game &game) {
    constexpr int kTicks = 0x118;
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(16, 3);
    canvas.printInMiddle(game.words(game.episode.words.gameOver));
    canvas.show();
    game.console.forgetKeys();
    game.console.waitForKey(kTicks);
}

void refuseSwimming(Game &game) {
    game.console.waitForSound();
    keenSays(game, game.words(0x1bcd));
    game.world->showAgain();
}

void findWetsuit(Game &game) {
    game.console.waitForSound();
    keenSaysGladly(game, game.words(0x1bdb));
    game.world->showAgain();
}

} // namespace reluva::keen::galaxy::episode4
