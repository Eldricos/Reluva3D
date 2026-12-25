// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune's rules, without its screen or its files.

#include "engines/wof/game/answer.h"
#include "engines/wof/game/chance.h"
#include "engines/wof/game/computer.h"
#include "engines/wof/game/rules.h"
#include "tests/support/test.h"

#include <initializer_list>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::wof;

namespace {

const Round::Rows kRows = {"   BANANA    ", "             ", "  IT'S A TIE ", "             "};

void testLetters() {
    CHECK(isVowel('A') && isVowel('U') && !isVowel('Y') && !isVowel(' ') && !isVowel('\0'));
    Players players;
    Round round(kRows, players, 0);
    CHECK(round.consonantsLeft() == 6 && round.vowelsLeft() == 7 && round.hidden() == 13);
    CHECK(round.hiddenPercent() == 100 && round.uncalled().size() == 26);
    // Only letters are hidden.
    CHECK(!round.isShown(3, 0) && round.isShown(0, 0) && round.isShown(4, 2) && !round.isShown(5, 2));

    CHECK(round.call('A') == 4 && round.call('N') == 2 && round.call('Z') == 0);
    CHECK(!round.isUncalled('A') && !round.isUncalled('Z') && round.isUncalled('B'));
    CHECK(round.isShown(4, 0) && !round.isShown(3, 0));
    CHECK(round.consonantsLeft() == 4 && round.vowelsLeft() == 3 && round.hiddenPercent() == 53);
    CHECK(round.uncalled() == "BCDEFGHIJKLMOPQRSTUVWXY");

    // No letters at all.
    const std::string empty(kBoardColumns, ' ');
    CHECK(Round({empty, empty, empty, empty}, players, 0).hiddenPercent() == 0);
}

void testScores() {
    Players players;
    players[0] = {"ANN", false, 900, 5000, 1};
    players[2] = {"CAT", true, 300, 700, 0};
    Round round(kRows, players, 2);
    // Only what's for the round itself starts again.
    CHECK(players[0].score == 0 && players[2].score == 0 && players[0].total == 5000 && players[0].freeSpins == 1);
    CHECK(round.current() == 2 && round.player().name == "CAT");

    round.earn(50, 4);
    CHECK(round.player().score == 200 && !round.canBuyVowel());
    round.earn(50, 1);
    CHECK(round.canBuyVowel() && round.canSpin());
    round.payForVowel();
    CHECK(round.player().score == 0);
    round.passTurn();
    CHECK(round.current() == 0);
    round.earn(600, 2);
    round.winFreeSpin();
    round.goBankrupt();
    CHECK(players[0].score == 0 && players[0].freeSpins == 2 && players[0].total == 5000);
    round.useFreeSpin();
    CHECK(players[0].freeSpins == 1);

    // Nothing left to spin for, or to buy.
    for (const char letter : {'B', 'N', 'T', 'S'})
        round.call(letter);
    round.earn(600, 2);
    CHECK(!round.canSpin() && round.canBuyVowel());
    for (const char letter : {'A', 'I', 'E'})
        round.call(letter);
    CHECK(!round.canBuyVowel() && !round.hidden() && !round.solved());

    round.solve();
    CHECK(round.solved() && players[0].score == 1200 && players[0].total == 6200);
    Round poor(kRows, players, 1);
    poor.earn(100, 1);
    poor.solve();
    CHECK(players[1].score == kLeastWin && players[1].total == kLeastWin && players[0].total == 6200);
}

void testAnswer() {
    Players players;
    Round round(kRows, players, 0);
    round.call('A');
    round.call('T');
    Answer answer(round);
    CHECK(answer.letters() == "BNNISIE" && answer.gaps().size() == 7 && answer.empty() && !answer.full());
    CHECK(answer.next().column == 3 && answer.next().row == 0);
    for (const char letter : std::string("BNNIX"))
        answer.type(letter);
    CHECK(answer.next().column == 10 && answer.next().row == 2);
    answer.takeBack();
    CHECK(answer.next().column == 5 && answer.next().row == 2);
    for (const char letter : std::string("SI"))
        answer.type(letter);
    CHECK(!answer.right() && !answer.full());
    answer.type('E');
    CHECK(answer.right() && answer.full());
    answer.takeBack();
    answer.type('F');
    CHECK(!answer.right() && answer.full());
}

void testChance() {
    // Microsoft C's first two for a seed of 1: 41 and 18467.
    Chance chance;
    CHECK(chance.between(0, 100) == 41);
    CHECK(chance.between(10, 12) == 10 + 18467 % 3);
    std::set<int> seen;
    for (int i = 0; i < 200; ++i)
        seen.insert(chance.between(7, 13));
    CHECK(seen.size() == 7 && *seen.begin() == 7 && *seen.rbegin() == 13);
    // The seed is 16 bits of the time.
    chance.waitedMs = 65536 + 1;
    chance.seedFromWait();
    CHECK(chance.seed == 1 && chance.between(0, 100) == 41);
}

void testWinner() {
    Players players;
    CHECK(!winnerOf(players));
    players[1].total = 200;
    CHECK(winnerOf(players) == 1);
    // Two with the most are a tie, but not two with less.
    players[2].total = 200;
    CHECK(!winnerOf(players));
    players[0].total = 300;
    CHECK(winnerOf(players) == 0);
}

void testChampions() {
    const Champion back = champion(Player{"ANN", false, 0, 8600, 0, 2, 1400});
    CHECK(back.name == "ANN" && back.visits == 3 && back.winnings == 10000);

    std::vector<Champion> list;
    CHECK(addChampion(list, {"BO", 1, 500}) && addChampion(list, {"CY", 1, 700}) && addChampion(list, {"DEE", 1, 500}));
    // Before the one with as much.
    CHECK(list[0].name == "CY" && list[1].name == "DEE" && list[2].name == "BO");
    while (list.size() < kChampions)
        CHECK(addChampion(list, {"E", 1, 600}));
    CHECK(!addChampion(list, {"F", 1, 499}) && list.size() == kChampions && list.back().name == "BO");
    // With as much as the last, they take their place.
    CHECK(addChampion(list, {"G", 1, 500}) && list.size() == kChampions && list.back().name == "DEE");
    CHECK(list[kChampions - 2].name == "G");
}

Program letterOrders() {
    Program program;
    program.vowels = "EAIOU";
    program.consonants = "TNSRLHDCMPBGYFWKVJXQZ";
    return program;
}

// What it does for each number it can draw, 0 to 100: s to spin, c to spin and be careless, v for a vowel, ! to solve.
std::string choices(const Round &round) {
    const Program program = letterOrders();
    std::string chosen(101, '?');
    for (uint32_t seed = 0; chosen.find('?') != std::string::npos && seed < 100000; ++seed) {
        Chance chance = {seed};
        Chance same = {seed};
        ComputerPlayer computer(program, chance);
        const ComputerPlayer::Move move = computer.choose(round);
        chosen[size_t(same.between(0, 100))] = computer.careless()                    ? 'c'
                                               : move == ComputerPlayer::Move::kSpin  ? 's'
                                               : move == ComputerPlayer::Move::kVowel ? 'v'
                                                                                      : '!';
        CHECK(!computer.careless() || move == ComputerPlayer::Move::kSpin);
        CHECK(chance.seed == same.seed);
    }
    return chosen;
}

// `times` of each letter, in turn.
std::string runs(std::initializer_list<std::pair<char, size_t>> letters) {
    std::string all;
    for (const auto &[letter, times] : letters)
        all.append(times, letter);
    return all;
}

void testComputerMoves() {
    Players players;
    Round round({"TTTNNNAASS   ", "             ", "             ", "             "}, players, 0);
    round.earn(1000, 1);
    CHECK(choices(round) == runs({{'s', 101}}));
    // From 70% on down, a vowel, if it can pay for one.
    round.call('T');
    CHECK(round.hiddenPercent() == 70 && choices(round) == runs({{'c', 10}, {'v', 21}, {'s', 70}}));
    round.goBankrupt();
    CHECK(choices(round) == runs({{'c', 10}, {'s', 91}}));
    round.earn(1000, 1);
    round.call('N');
    CHECK(round.hiddenPercent() == 40 && choices(round) == runs({{'c', 10}, {'v', 21}, {'s', 70}}));
    // Below 40% it may solve, for more than $500.
    round.call('A');
    CHECK(round.hiddenPercent() == 20 && choices(round) == runs({{'c', 10}, {'s', 71}, {'!', 20}}));
    round.goBankrupt();
    round.earn(500, 1);
    CHECK(choices(round) == runs({{'c', 10}, {'s', 91}}));

    // Below 20% it always does, and once only vowels are left, however many.
    Round last({"TTTTTTTTTTTS ", "             ", "             ", "             "}, players, 0);
    last.call('T');
    CHECK(last.hiddenPercent() == 8 && choices(last) == runs({{'!', 101}}));
    Round vowels({"AAAAAAAAAAAAT", "             ", "             ", "             "}, players, 0);
    vowels.call('T');
    vowels.earn(1000, 1);
    CHECK(vowels.hiddenPercent() == 92 && choices(vowels) == runs({{'!', 101}}));
}

void testComputerLetters() {
    const Program program = letterOrders();
    Players players;
    Round round({"TTTTTTTTTT   ", "NNNNSSSAAA   ", "             ", "             "}, players, 0);
    for (const char letter : std::string("TNRLHDCMPBGYFE"))
        round.call(letter);
    Chance chance;
    ComputerPlayer computer(program, chance);
    std::set<char> careful;
    std::set<char> careless;
    std::set<char> vowels;
    int freeSpins = 0;
    for (int i = 0; i < 4000; ++i) {
        computer.choose(round);
        (computer.careless() ? careless : careful).insert(computer.consonant(round));
        vowels.insert(computer.vowel(round));
        freeSpins += computer.usesFreeSpin();
    }
    // The first from its place on that's uncalled; careless, whatever is there, among the seven after the first.
    CHECK(careful == std::set<char>({'S', 'W'}));
    CHECK(careless == std::set<char>({'C', 'M', 'P', 'B', 'G', 'Y', 'F'}));
    CHECK(vowels == std::set<char>({'A', 'I', 'O', 'U'}));
    CHECK(freeSpins > 1800 && freeSpins < 2200);

    // It goes round the end of the order.
    for (const char letter : std::string("WKVJXQZ"))
        round.call(letter);
    computer.choose(round);
    while (computer.careless())
        computer.choose(round);
    CHECK(computer.consonant(round) == 'S');
}

} // namespace

static const test::Suite
    kSuite("wof.unit.rules",
           {{"letters", [](const std::filesystem::path &) { testLetters(); }},
            {"scores", [](const std::filesystem::path &) { testScores(); }},
            {"the answer", [](const std::filesystem::path &) { testAnswer(); }},
            {"who wins", [](const std::filesystem::path &) { testWinner(); }},
            {"champions", [](const std::filesystem::path &) { testChampions(); }},
            {"random numbers", [](const std::filesystem::path &) { testChance(); }},
            {"the computer's moves", [](const std::filesystem::path &) { testComputerMoves(); }},
            {"the computer's letters", [](const std::filesystem::path &) { testComputerLetters(); }}});
