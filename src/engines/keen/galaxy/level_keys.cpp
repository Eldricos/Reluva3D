// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/level_keys.h"

#include "common/developer.h"
#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/control_panel.h"
#include "engines/keen/galaxy/developer_keys.h"
#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/help.h"
#include "engines/keen/galaxy/status.h"
#include "engines/keen/galaxy/world.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

constexpr int kPlenty = 99;

// Shows some words in a window until a key's pressed.
void tell(Game &game, int columns, int rows, uint16_t text) {
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(columns, rows);
    canvas.printInMiddle(game.words(text));
    canvas.show();
    game.console.forgetKeys();
    game.console.waitForKey();
}

// The keys with F10; whether one of them did something (0x73ac).
bool cheat(World &world) {
    Game &game = world.game;
    const Words &words = game.episode.words;
    const auto held = [&game](uint8_t key) { return game.console.keyboard().held(key); };
    const auto turn = [&game](bool &cheat, int columns, int rows, uint16_t on, uint16_t off) {
        cheat = !cheat;
        tell(game, columns, rows, cheat ? on : off);
    };
    const auto askNumber = [&game](int columns, uint16_t question, int most) {
        return Canvas(game.console, game.data.graphics, game.page).askNumber(columns, game.words(question), most);
    };
    if (held(scan::kE)) {
        world.leaving = Leaving::kDone;
    } else if (held(scan::kG)) {
        turn(game.god, 12, 2, words.godOn, words.godOff);
    } else if (held(scan::kI)) {
        tell(game, 12, 3, words.freeItems);
        game.progress.keys.fill(kPlenty);
        game.progress.shots = kPlenty;
        game.progress.gear = true;
        world.addScore(3000);
    } else if (held(scan::kJ)) {
        turn(world.freeJumps, 18, 3, words.jumpOn, words.jumpOff);
    } else if (held(scan::kN)) {
        const bool clips = world.keen.clipping != Clipping::kNone;
        world.keen.clipping = clips ? Clipping::kNone : Clipping::kNormal;
        tell(game, 18, 3, clips ? words.noClippingOn : words.noClippingOff);
    } else if (held(scan::kS)) {
        turn(game.slow, 18, 3, words.slowOn, words.slowOff);
    } else if (held(scan::kV)) {
        constexpr int kMost = 8;
        game.extraFrames = askNumber(30, words.extraFrames, kMost).value_or(game.extraFrames);
    } else if (held(scan::kW)) {
        constexpr int kMost = 18; // in episode 5 too, whose numbers have gaps
        if (const auto level = askNumber(26, words.warp, kMost); level && *level > 0 && game.hasLevel(*level)) {
            game.progress.level = *level;
            world.leaving = Leaving::kReplay;
        }
    } else {
        return hearTestKeys(world);
    }
    return true;
}

// Three letters together, and none of the others near them.
bool holdsCheat(const Keyboard &keyboard) {
    for (uint8_t key = scan::kA; key <= scan::kZ; ++key)
        if (keyboard.held(key) != (key == scan::kA))
            return false;
    return keyboard.held(scan::kB) && keyboard.held(scan::kT);
}

void giveCheat(Game &game) {
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(20, 7);
    canvas.setY(canvas.y() + 2);
    canvas.printCentred(game.words(game.episode.words.cheat));
    canvas.show();
    game.console.forgetKeys();
    game.console.waitForKey();
    game.progress.shots = kPlenty;
    ++game.progress.lives;
    game.progress.keys.fill(1);
    game.progress.gear = game.progress.gear || !game.episode.keepsGear; // a keycard is a key too
}

} // namespace

void hearKeys(World &world) {
    Game &game = world.game;
    Console &console = game.console;
    const Keyboard &keyboard = console.keyboard();
    const uint8_t key = console.key();
    const auto songAgain = [&] { console.startSong(game.data.program.levelSong(world.level.number())); };
    const auto showAgain = [&] {
        world.showAgain();
        console.skipTime();
    };
    endFullRecording(world);
    if (keyboard.held(scan::kEnter)) {
        if (keyboard.held(scan::kA) && keyboard.held(scan::k2)) {
            game.cheats = true;
            Canvas canvas(console, game.data.graphics, game.page);
            canvas.open(20, 2);
            canvas.setY(canvas.y() + 2);
            canvas.print(game.words(game.episode.words.cheatKeys));
            canvas.showAndWait(0);
        }
        showStatus(game);
        console.forgetKeys();
        showAgain();
    } else if (std::exchange(world.paused, false) || key == scan::kP) {
        console.stopSong();
        tell(game, 8, 3, game.episode.words.paused);
        showAgain();
        songAgain();
    } else if (key == scan::kF1) {
        console.stopSong();
        showHelp(game);
        songAgain();
        world.scoreBox.own.fill(-1);
        console.forgetKeys();
        showAgain();
    } else if (key == scan::kEscape || (key >= scan::kF2 && key <= scan::kF7)) {
        console.stopSong();
        game.panel->open();
        console.forgetKeys();
        world.scoreBox.own.fill(-1);
        if (!game.options.scoreBox)
            world.sprites.erase(world.scoreBox.sprite);
        if (game.request.newGame != Difficulty::kNone) {
            world.leaving = Leaving::kNewGame;
        } else if (game.request.load) {
            world.leaving = Leaving::kLoaded;
        } else if (std::exchange(game.request.toTitle, false)) {
            world.leaving = Leaving::kToTitle;
        } else {
            songAgain();
            showAgain();
        }
    } else if (key == scan::kF9 && developerMode()) {
        console.stopSong();
        showPrompt(game);
        console.forgetKeys();
        showAgain();
        songAgain();
    } else if (holdsCheat(keyboard)) {
        giveCheat(game);
        showAgain();
    } else if (game.cheats && keyboard.held(scan::kF10) && cheat(world)) {
        console.forgetKeys();
        showAgain();
    } else if (keyboard.held(scan::kE) && keyboard.held(scan::kN) && keyboard.held(scan::kD)) {
        // The way to see the ending at once.
        game.episode.win(world);
    }
}

} // namespace reluva::keen::galaxy
