// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/bonus_play.h"

#include "engines/wof/game/keys.h"

#include <cstddef>
#include <utility>

namespace reluva::wof {

namespace {

constexpr size_t kApplause = 0x968;

} // namespace

BonusPlay::BonusPlay(Stage &stage)
    : _stage(stage), _flow(stage.flow), _panels(stage.screen.surface(), stage.data), _solving(stage) {
}

// The prize (0x4001).

void BonusPlay::start(const Puzzle &puzzle, int seat, Flow::Next done) {
    _puzzle = puzzle;
    _seat = seat;
    _done = std::move(done);
    _prize = 0;
    _panels.askPrize(player().name);
    _panels.markPrize(_prize);
    _flow.ask(Question::kPrize, [this](uint32_t key) { choosePrize(key); });
}

void BonusPlay::choosePrize(uint32_t key) {
    if (isReturn(key))
        return showPuzzle();
    if (key != key::kUp && key != key::kDown)
        return;
    _panels.markPrize(_prize);
    _prize = (_prize + (key == key::kDown ? 1 : kPrizes - 1)) % kPrizes;
    _panels.markPrize(_prize);
}

// The letters (0x41f6, 0x4101).

void BonusPlay::showPuzzle() {
    _letters.emplace(_puzzle.rows);
    _stage.screen.drawBoard(_puzzle.rows, _stage.data.program.categories[size_t(_puzzle.category)], kRounds,
                            _stage.chance.seed);
    _stage.screen.drawAlphabet();
    _consonants.clear();
    _panels.askConsonants();
    _flow.ask(Question::kBonusConsonants, [this](uint32_t key) { takeConsonant(key); });
}

void BonusPlay::takeConsonant(uint32_t key) {
    const char letter = letterOf(key);
    const bool full = _consonants.size() == size_t(kBonusConsonants);
    if (letter && !isVowel(letter) && !full && _consonants.find(letter) == std::string::npos) {
        _panels.drawConsonant(int(_consonants.size()), letter);
        _consonants += letter;
    } else if (takesBack(key) && !_consonants.empty()) {
        _consonants.pop_back();
        _panels.eraseConsonant(int(_consonants.size()));
    } else if (isReturn(key) && full) {
        _panels.clearConsonantsAsked();
        askVowel();
    }
}

void BonusPlay::askVowel() {
    _vowel = 0;
    _panels.askVowel();
    _flow.ask(Question::kBonusVowel, [this](uint32_t key) { takeVowel(key); });
}

void BonusPlay::takeVowel(uint32_t key) {
    if (isVowel(letterOf(key))) {
        _vowel = letterOf(key);
        _panels.drawVowel(_vowel);
    } else if (key == key::kBackspace) {
        _vowel = 0;
        _panels.eraseVowel();
    } else if (isReturn(key) && _vowel) {
        _panels.clearVowelAsked();
        showLetters();
    }
}

// 0x1cda
void BonusPlay::showLetters() {
    const std::string chosen = _consonants + _vowel;
    Steps steps = _stage.screen.reveal(_letters->rows(), chosen, Reveal::kChosen);
    for (const char letter : chosen)
        _letters->call(letter);
    _flow.play(std::move(steps), [this] { solve(); });
}

// The answer, one try (0x0589).

void BonusPlay::solve() {
    _flow.silence();
    _stage.screen.clearClock();
    // Its text is shown even if the six letters were all there are.
    _solving.begin(*_letters, false, true, [this](Solving::Outcome outcome) { judge(outcome); });
}

void BonusPlay::judge(Solving::Outcome outcome) {
    if (outcome == Solving::Outcome::kRight)
        return win();
    // 0x068d, 0x335e
    _flow.play(_stage.screen.reveal(_letters->rows(), _letters->uncalled(), Reveal::kRest),
               [this, late = outcome == Solving::Outcome::kLate] {
                   if (late)
                       finish(false);
                   else
                       _flow.pause([this] { finish(false); });
               });
}

// 0x31e0
void BonusPlay::win() {
    _flow.sound(TuneId::kSolved);
    _flow.say(kApplause);
    player().total += kPrizeWorth[size_t(_prize)];
    for (Player &seat : _stage.players)
        seat.score = seat.freeSpins = 0;
    _flow.lookAtKeys([this] {
        _stage.screen.drawScores(_stage.players);
        _flow.play(_stage.screen.reveal(_letters->rows(), _letters->uncalled(), Reveal::kRest), [this] { showWin(); });
    });
}

void BonusPlay::showWin() {
    _flow.silence();
    _stage.screen.clearSaid();
    finish(true);
}

void BonusPlay::finish(bool won) {
    _panels.drawOutcome(player().name, won, _prize, player().total);
    _done();
}

} // namespace reluva::wof
