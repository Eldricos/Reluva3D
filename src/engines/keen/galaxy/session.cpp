// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/session.h"

#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/help.h"
#include "engines/keen/galaxy/world.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

constexpr int kDoneSound = 0xd;

// Has the player choose whether to try the level again, or to go back to the map (0x6632).
bool triesAgain(Game &game) {
    const Words &words = game.episode.words;
    Console &console = game.console;
    Canvas canvas(console, game.data.graphics, game.page);
    canvas.open(20, 8);
    canvas.setY(canvas.y() + 3);
    canvas.printCentred(game.words(words.notPast));
    const int again = canvas.y() + 0x16;
    const std::string name = game.data.program.farText(words.levelNames + size_t(game.progress.level) * 4);
    constexpr int kTwoLines = 15;
    if (canvas.measure(name).height < kTwoLines)
        canvas.setY(canvas.y() + 4);
    canvas.printCentred(name);
    canvas.setY(again + 2);
    canvas.printCentred(game.words(words.tryAgain));
    canvas.setY(canvas.y() + 4);
    const int leave = canvas.y() - 2;
    canvas.printCentred(game.words(words.exitToMap));

    const Canvas::Area &area = canvas.area();
    const auto drawBox = [&](int y, uint8_t color) {
        const int left = area.left + 4;
        const int right = area.left + area.width - 4;
        for (const int line : {0, 1, 12, 13})
            canvas.across(left, right, y + line, color);
        for (const int column : {left, left + 1, right - 1, right})
            canvas.down(y + 1, y + 11, column, color);
    };
    console.forgetKeys();
    bool stays = true;
    while (true) {
        constexpr uint8_t kRed = 12;
        constexpr uint8_t kBlue = 1;
        constexpr uint8_t kWhite = 15;
        const int y = stays ? again : leave;
        drawBox(y, (console.clock() >> 4) & 1 ? kRed : kBlue);
        canvas.show();
        drawBox(y, kWhite);
        console.frames(1);
        const uint8_t key = console.key();
        console.keyboard().forgetLast();
        const Controls controls = console.controls();
        if (key == scan::kEscape)
            return false;
        if (key == scan::kEnter || key == scan::kSpace || controls.jump || controls.pogo)
            return stays;
        if (key == scan::kUp || controls.y < 0)
            stays = true;
        else if (key == scan::kDown || controls.y > 0)
            stays = false;
    }
}

void sayOneMoment(Game &game) {
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(26, 8);
    canvas.setY(canvas.y() + 0x19);
    canvas.printCentred(game.words(game.episode.words.oneMoment));
    canvas.show();
}

} // namespace

bool isBelow(const Game &game) {
    return game.progress.level == 0 && game.episode.isBelow && game.episode.isBelow(*game.world);
}

void enterLevel(Game &game) {
    // The picture beside the words, and those of a spinning part of it.
    constexpr int kParts = 5;
    // The original shows them as its files are read; here each is there for as long.
    constexpr int kPartFrames = 8;
    constexpr int kPictureWidth = 0x30;
    const size_t picture = game.episode.screens.entering;
    Console &console = game.console;
    if (!game.showsScores) {
        const Words &words = game.episode.words;
        Canvas canvas(console, game.data.graphics, game.page);
        canvas.open(26, 8);
        Canvas::Area area = canvas.area();
        canvas.picture(picture, area.left, area.top);
        area.left += kPictureWidth;
        area.width -= kPictureWidth;
        const std::string text = game.isDemo() ? game.words(words.demo)
                                 : isBelow(game)
                                     ? game.words(words.enteringBelow)
                                     : game.data.program.farText(words.entering + size_t(game.progress.level) * 4);
        canvas.setArea(area);
        canvas.setY(area.top + (area.height - canvas.measure(text).height) / 2 - 4);
        canvas.printCentred(text);
        for (int i = 0; i < kParts; ++i) {
            canvas.picture(picture + 1 + size_t(i), area.left - 0x18, area.top + 0x28);
            canvas.show();
            console.frames(kPartFrames);
        }
    }
    console.fadeOut();
}

void playGame(Game &game, int firstLevel) {
    Progress &progress = game.progress;
    game.lastDone = -1;
    Leaving how = Leaving::kNot;
    while (true) {
        Request request = std::exchange(game.request, {});
        std::optional<World> world;
        game.recording.reset();
        if (request.record) {
            game.recording = Demo{.level = *request.record, .keys = {}};
            progress.level = *request.record;
        }
        if (request.load) {
            progress = request.load->progress;
            world.emplace(game, game.map(progress.level), *request.load);
            how = Leaving::kLoaded;
        } else {
            if (request.newGame != Difficulty::kNone) {
                progress = {};
                progress.difficulty = request.newGame;
                progress.level = firstLevel;
                game.lastDone = -1;
                how = Leaving::kNewGame;
            }
            world.emplace(game, game.map(progress.level), how);
            enterLevel(game);
        }
        game.console.waitForSound();
        // The map puts the level that he enters into the progress.
        const int level = world->level.number();
        how = world->play();
        game.world = nullptr;
        if (how != Leaving::kLoaded) {
            progress.keys = {};
            progress.gear = progress.gear && game.episode.keepsGear;
        }
        game.lastDone = -1;
        const auto finish = [&] {
            game.console.play(kDoneSound);
            game.lastDone = level;
            progress.done[size_t(level)] = how == Leaving::kFused ? kFusedLevel : 1;
            progress.level = 0;
        };
        const auto win = [&] {
            game.console.fadeOut();
            showEnding(game);
            enterScore(game);
        };
        switch (how) {
        case Leaving::kDied:
            if (--progress.lives >= 0 && !triesAgain(game))
                progress.level = 0;
            break;
        case Leaving::kRescued:
        case Leaving::kFused:
            finish();
            if (game.episode.goOn(game, level)) {
                win();
                return;
            }
            break;
        case Leaving::kWon:
            win();
            return;
        case Leaving::kDone:
        case Leaving::kFlown:
        case Leaving::kDoneBeyond:
            if (level != 0)
                finish();
            else
                sayOneMoment(game);
            break;
        case Leaving::kToTitle:
            return;
        default:
            break;
        }
        if (progress.lives < 0) {
            game.episode.endGame(game);
            enterScore(game);
            return;
        }
    }
}

} // namespace reluva::keen::galaxy
