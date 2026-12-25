// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/game.h"

#include "engines/wof/game/keys.h"
#include "engines/wof/game/rules.h"

#include <cstddef>
#include <optional>
#include <utility>

namespace reluva::wof {

namespace {

// What's said, by its place in the program.
constexpr size_t kAnyKeyFor = 0x84c;
constexpr size_t kBonusRound = 0x83d;
constexpr size_t kTied = 0xca0;
constexpr size_t kNewGame = 0xc87;
constexpr size_t kChampionsKey = 0xc31;
constexpr size_t kAgainKeys = 0xc08;
constexpr size_t kAgainKey = 0xc72;
constexpr size_t kExitKey = 0xc57;

} // namespace

Game::Game(const GameData &data, Sounds sounds, Keeper keeper)
    : _stage(data, std::move(sounds)), _keeper(std::move(keeper)), _panels(_stage.screen.surface(), data),
      _puzzles(data.puzzles), _champions(data.champions), _newPlayers(_stage, _others), _round(_stage), _bonus(_stage) {
}

void Game::start(uint64_t nowMs) {
    _stage.flow.begin(nowMs, [this] { showTitle(); });
}

// 0x1f28
void Game::showTitle() {
    Flow &flow = _stage.flow;
    const auto &board = _stage.data.program.titleBoard;
    _stage.screen.drawBoard(board, "", -1, _stage.chance.seed);
    _panels.drawTitle();
    flow.sound(TuneId::kTitle);
    // Its tune ends as the players are asked for, when the original stops its timer (0x1b11).
    const auto begin = [this, &flow] {
        flow.silence();
        newGame();
    };
    flow.playUntilKey(
        _stage.screen.reveal(board, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", Reveal::kRest),
        [&flow, begin] { flow.ask(Question::kTitle, [begin](uint32_t) { begin(); }); },
        [this, &flow, begin] { flow.play(_stage.screen.leaveBoard(), begin); });
}

// 0x0043
void Game::newGame() {
    _panels.clearUnderBoard();
    _others = _champions;
    _newPlayers.start([this] {
        pickPuzzles();
        playRound(0);
    });
}

// 0x4384
void Game::pickPuzzles() {
    const int games = _puzzles.games();
    _game = _stage.chance.between(0, games - 1);
    for (int tried = 0; tried < games && _puzzles.used(_game); ++tried)
        _game = (_game + 1) % games;
    if (_puzzles.used(_game)) {
        for (int game = 0; game < games; ++game)
            _puzzles.setUsed(game, false);
        _game = _stage.chance.between(0, games - 1);
    }
    _puzzles.setUsed(_game, true);
    _keeper.puzzles(_puzzles);
}

Puzzle Game::puzzle(int number) const {
    Puzzle puzzle;
    // None is damaged: GameData::open() has looked at them all.
    _puzzles.read(_game * Puzzles::kInGame + number, _stage.data.program.rowKeys, puzzle);
    return puzzle;
}

void Game::playRound(int number) {
    _puzzleOpen = true;
    _round.start(puzzle(number), number, [this, number] {
        if (number + 1 < kRounds)
            playRound(number + 1);
        else
            endRounds();
    });
}

// 0x2079
void Game::endRounds() {
    _puzzleOpen = false;
    Flow &flow = _stage.flow;
    flow.say(kAnyKeyFor, kBonusRound);
    flow.ask(Question::kAfterRounds, [this, &flow](uint32_t) {
        flow.silence();
        const std::optional<int> winner = winnerOf(_stage.players);
        if (winner)
            return _stage.players[size_t(*winner)].computer ? decline(*winner) : playBonus(*winner);
        // 0x3fd0
        flow.say(kTied, kNewGame);
        flow.ask(Question::kAfterRounds, [this](uint32_t) { newGame(); });
    });
}

void Game::playBonus(int winner) {
    _puzzleOpen = true;
    _bonus.start(puzzle(kRounds), winner, [this, winner] {
        _puzzleOpen = false;
        // Without a place in the list, it stays as it was before the game (0x4818).
        if (addChampion(_others, champion(_stage.players[size_t(winner)]))) {
            _champions = _others;
            _keeper.champions(_champions);
        }
        askAgain();
    });
}

// 0x3e22
void Game::decline(int winner) {
    _champions = _others;
    _keeper.champions(_champions);
    _panels.clearUnderBoard();
    for (Player &player : _stage.players)
        player.score = 0;
    _stage.screen.drawScores(_stage.players);
    _panels.drawExcuse(_stage.players[size_t(winner)].name, _stage.chance.between(0, 2));
    askAgain();
}

// 0x3f1a
void Game::askAgain() {
    const Program &program = _stage.data.program;
    _stage.screen.sayAtFoot(program.text(kChampionsKey), program.text(kAgainKeys));
    _stage.flow.ask(Question::kAgain, [this](uint32_t key) {
        if (letterOf(key) == 'A')
            newGame();
        else if (letterOf(key) == 'E')
            _stage.flow.leave();
        else if (key == key::kSpace)
            showChampions();
    });
}

void Game::showChampions() {
    const Program &program = _stage.data.program;
    // The list in memory, which isn't what was saved if there was no place for the winner.
    _panels.drawChampions(_others);
    _stage.screen.sayAtFoot(program.text(kAgainKey), program.text(kExitKey));
    _stage.flow.ask(Question::kAgain, [this](uint32_t key) {
        if (letterOf(key) == 'A')
            newGame();
        else if (letterOf(key) == 'E')
            _stage.flow.leave();
    });
}

} // namespace reluva::wof
