// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/game.h"

#include "engines/paganitzu/ui/boxes.h"
#include "engines/paganitzu/ui/ending.h"
#include "engines/paganitzu/ui/story.h"
#include "engines/paganitzu/ui/title.h"

#include <cstdlib>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr int kHalfTicks = 2;

// The pause's box is over these cells of the top row (0x6a06).
constexpr int kPauseFirst = 6;
constexpr int kPauseLast = 11;

} // namespace

Game::Game(System &system, const GameTarget &target, const Artwork &art, uint32_t seed)
    : _target(target), _slots(target.savePath, target.path), _scores(target.savePath, target.path), _painter(art),
      _console(system, target, _painter.screen()), _stage(_painter, _console, _state, seed),
      _rules(_state, art.rooms, _stage, seed + 1), _menu(_painter, _console, _slots, _state, seed + 2),
      _scene(_painter, _console, seed + 3) {
}

Error Game::run() {
    const int slot = _target.resumeSave.empty() ? 0 : std::atoi(_target.resumeSave.c_str());
    if (slot)
        if (const Error err = _slots.load(slot, _state))
            return err;
    if (Error err = _console.open())
        return err;
    _scores.load(_painter.art().titleTexts.bestPlayers);
    if (slot) {
        _stage.openPanel();
        _rules.resume();
    } else {
        _console.controls().setInBox(true);
        playStory(_scene);
        if (!visitTitle())
            return Error::success();
    }
    while (!_console.isLeaving()) {
        if (_state.dead ? playDead() : playPass())
            continue;
        _console.controls().setInBox(true);
        _console.startProgram(true);
        if (std::exchange(_isWon, false))
            Ending(_scene).play();
        if (!visitTitle())
            break;
    }
    return Error::success();
}

/** The title, with the last game's score; whether the player starts another. */
bool Game::visitTitle() {
    Title title(_scene, _scores);
    title.enterScore(_state.score);
    if (title.run() == Title::Choice::kLeave)
        return false;
    _console.controls().setInBox(false);
    _console.startProgram(false);
    startGame();
    return true;
}

void Game::startGame() {
    _state = {};
    _stage.openPanel();
    _rules.startGame();
}

/** False once the game is over or won. */
bool Game::playPass() {
    constexpr int kFlows = 8; // the original's water flows as often as the PC manages
    _rules.beginPass();
    for (const bool second : {false, true}) {
        const uint64_t start = _console.tick();
        int step = 0;
        if (!_rules.alIsHalfWay()) {
            const Asked asked = readCommands();
            if (asked == Asked::kEnd || asked == Asked::kNewPass)
                return asked == Asked::kNewPass;
            if (asked == Asked::kNothing)
                step = _console.controls().step();
        }
        const Outcome outcome = second ? _rules.secondHalf(step) : _rules.firstHalf(step);
        if (outcome != Outcome::kGoesOn)
            return goesOn(outcome);
        _stage.sparkle(second);
        if (second) {
            const uint64_t flowing = (start + 1) * Console::kTickClocks;
            for (int i = 0; i < kFlows; ++i) {
                _console.waitForClock(flowing + uint64_t(i) * Console::kTickClocks / kFlows);
                _rules.flowWater();
            }
        }
        _console.waitForTick(start + uint64_t(kHalfTicks));
    }
    const Outcome outcome = _rules.endPass();
    _stage.endPass();
    return goesOn(outcome);
}

bool Game::goesOn(Outcome outcome) {
    _isWon = outcome == Outcome::kWon;
    return !_isWon;
}

bool Game::playDead() {
    const uint64_t start = _console.tick();
    if (const Asked asked = readCommands(); asked == Asked::kEnd || asked == Asked::kNewPass)
        return asked == Asked::kNewPass;
    _rules.deadHalf();
    _stage.lieDead();
    _rules.flowWater();
    _console.waitForTick(start + uint64_t(_stage.deadHalfTicks()));
    return true;
}

// The program doesn't look at these while an arrow is held (0x29cb); here a press is never missed.
Game::Asked Game::readCommands() {
    Controls &controls = _console.controls();
    if (controls.take(Command::kMenu))
        return openMenu();
    if (controls.take(Command::kGiveUp) || (_state.dead && controls.take(Command::kStartAgain)))
        return startAgain();
    if (controls.take(Command::kPause)) {
        pause();
        return Asked::kWait;
    }
    controls.forget();
    return Asked::kNothing;
}

Game::Asked Game::openMenu() {
    const MenuChoice choice = _menu.run();
    _console.controls().setInBox(false);
    switch (choice.kind) {
    case MenuChoice::Kind::kGoOn:
        break;
    case MenuChoice::Kind::kLoaded:
        _stage.stateLoaded();
        _rules.resume();
        return Asked::kNewPass;
    case MenuChoice::Kind::kNewGame:
        startGame();
        return Asked::kNewPass;
    case MenuChoice::Kind::kQuit:
        return Asked::kEnd;
    case MenuChoice::Kind::kCode:
        _stage.redraw();
        switch (_rules.enterCode(choice.code)) {
        case Outcome::kRoomStarts:
            return Asked::kNewPass;
        case Outcome::kWon:
            _isWon = true;
            return Asked::kEnd;
        default:
            return Asked::kWait;
        }
    }
    _stage.redraw();
    return Asked::kWait;
}

Game::Asked Game::startAgain() {
    if (_rules.startAgain())
        return Asked::kNewPass;
    _menu.gameOver();
    return Asked::kEnd;
}

void Game::pause() {
    _console.controls().setInBox(true);
    openBox(_painter, _console, Painter::areaOf(kPauseFirst, kPauseLast));
    _painter.text(_painter.art().program.text(ProgramText::kPaused));
    _console.waitForKey();
    _console.controls().setInBox(false);
    _painter.cells(_state, kPauseFirst, kPauseLast);
    if (_state.al >= kPauseFirst && _state.al <= kPauseLast)
        _stage.redraw();
}

} // namespace reluva::paganitzu
