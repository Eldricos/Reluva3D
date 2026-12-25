// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/game.h"

#include "engines/paganitzu/ui/story.h"
#include "engines/paganitzu/ui/title.h"

#include <cstdlib>
#include <utility>

namespace reluva::paganitzu {

namespace {

constexpr int kHalfTicks = 2;

} // namespace

Game::Game(System &system, const GameTarget &target, const Artwork &art, uint32_t seed)
    : _target(target), _slots(art.part, target.savePath, target.path), _scores(art.part, target.savePath, target.path),
      _painter(art), _console(system, target, art.part, _painter.screen(), art.display),
      _play(makePlay(art.part, _painter, _console, seed)), _state(_play->state()), _rules(_play->rules()),
      _stage(_play->stage()), _menu(_painter, _console, _slots, _state, seed + 2),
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
        // The other parts set the palette once more after their stories, which takes its brightness.
        if (_painter.art().part != 1)
            _console.setCgaColors(Console::CgaColors::kPale);
        if (!visitTitle())
            return Error::success();
    }
    while (!_console.isLeaving()) {
        if (_state.dead && !_rules.playsOnDead() ? playDead() : playPass())
            continue;
        _console.controls().setInBox(true);
        _console.startProgram(true);
        _console.setCgaColors(Console::CgaColors::kBright);
        if (std::exchange(_isWon, false)) {
            if (_painter.art().part == 1)
                _console.setCgaColors(Console::CgaColors::kPlay);
            playEnding(_painter.art().part, _scene);
        }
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
    _console.setCgaColors(Console::CgaColors::kPlay);
    _state.clear();
    _stage.openPanel();
    _rules.startGame();
}

/** False once the game is over or won. */
bool Game::playPass() {
    const int flows = _stage.look().flows;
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
        if (second || _stage.look().flowsInBothHalves) {
            const uint64_t flowing = (start + 1) * Console::kTickClocks;
            for (int i = 0; i < flows; ++i) {
                _console.waitForClock(flowing + uint64_t(i) * Console::kTickClocks / uint64_t(flows));
                _rules.flow();
            }
            _stage.linger(second);
        }
        _console.waitForTick(start + uint64_t(kHalfTicks));
    }
    const Outcome outcome = _rules.endPass();
    _stage.endPass();
    return goesOn(outcome);
}

bool Game::goesOn(Outcome outcome) {
    if (outcome == Outcome::kMiddleScene) {
        _console.controls().setInBox(true);
        _console.startProgram(true);
        _console.setCgaColors(Console::CgaColors::kBright);
        playMiddleScene(_painter.art().part, _scene);
        _console.setCgaColors(Console::CgaColors::kPlay);
        _console.startProgram(false);
        _console.controls().setInBox(false);
        _stage.openPanel();
        _rules.startAfterScene();
    }
    _isWon = outcome == Outcome::kWon;
    return !_isWon;
}

bool Game::playDead() {
    const uint64_t start = _console.tick();
    if (const Asked asked = readCommands(); asked == Asked::kEnd || asked == Asked::kNewPass)
        return asked == Asked::kNewPass;
    _rules.deadHalf();
    _stage.lieDead();
    if (_stage.look().flowsWhenDead)
        _rules.flow();
    _console.waitForTick(start + uint64_t(_stage.deadHalfTicks()));
    return true;
}

// The program doesn't look at these while an arrow is held (0x29cb in paga1.002); here a press is never missed.
Game::Asked Game::readCommands() {
    Controls &controls = _console.controls();
    if (controls.take(Command::kMenu))
        return openMenu();
    if (controls.take(Command::kGiveUp) || (_state.dead && controls.take(Command::kStartAgain)))
        return startAgain();
    if (controls.take(Command::kPause)) {
        _stage.pause();
        return Asked::kWait;
    }
    if (!_state.dead && controls.take(Command::kUseThing) && _rules.useThing())
        return Asked::kWait;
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

} // namespace reluva::paganitzu
