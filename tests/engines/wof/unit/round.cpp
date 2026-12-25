// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A round of Wheel of Fortune as it's played, with files made up here. That
// it goes as the original's does is checked with its own files, by hand:
// docs/engines/wof/TESTING.md.

#include "common/events.h"
#include "engines/wof/game/round_play.h"
#include "tests/engines/wof/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <set>

using namespace reluva;
using namespace reluva::wof;

namespace {

using Question = RoundPlay::Question;

const Puzzle kPuzzle = {0, {"   TOTTER    ", "             ", "   IT'S      ", "             "}};
constexpr uint32_t kF1 = key::kF1;
constexpr uint32_t kF3 = key::kF1 + 2;
constexpr uint32_t kF5 = key::kF1 + 4;

// The game, a clock and a keyboard.
struct Table {
    explicit Table(const GameData &given, std::array<bool, 3> computers = {false, false, false})
        : data(given), screen(given), play(screen, given.program, chance,
                                           {[this](TuneId id) {
                                                sounds += id == TuneId::kTick       ? '.'
                                                          : id == TuneId::kDing     ? '!'
                                                          : id == TuneId::kTurnLost ? 'x'
                                                          : id == TuneId::kSolved   ? '*'
                                                                                    : '?';
                                            },
                                            [this] { sounds += '-'; }}) {
        for (size_t seat = 0; seat < players.size(); ++seat)
            players[seat] = {std::string(1, char('A' + seat)), computers[seat]};
    }

    void start(int number = 0) { play.start(kPuzzle, number, players, now); }
    void press(uint32_t key) { play.handleKey(key, now); }
    void type(const std::string &letters) {
        for (const char letter : letters)
            press(uint32_t(letter));
    }
    void pass(uint64_t ms) { play.update(now += ms); }
    // Until something is asked, or the round is over. The time it took, in ticks.
    uint64_t waitForQuestion() {
        const uint64_t from = msToTicks(now);
        for (int i = 0; i < 100000 && play.question() == Question::kNone && !play.over(); ++i)
            pass(5);
        CHECK(play.question() != Question::kNone || play.over());
        return msToTicks(now) - from;
    }
    // From its first screen to the first turn.
    void begin(int number = 0) {
        start(number);
        press(key::kSpace);
        waitForQuestion();
    }
    int wedge() const { return data.program.wheels[0][size_t(wedgeAt(screen.wheel()))]; }

    const GameData &data;
    Screen screen;
    Chance chance;
    std::string sounds;
    Players players;
    RoundPlay play;
    uint64_t now = 1000;
};

struct Stage {
    explicit Stage(const std::filesystem::path &folder) {
        test::makeWof(folder);
        CHECK(!data.open(folder));
    }
    // A table where the first player's first spin came to a sum.
    void spinToSum(Table &table) const {
        for (int wait = 0; wait < 100; ++wait) {
            table.begin();
            table.pass(16);
            table.press(kF1);
            table.waitForQuestion();
            if (table.play.question() == Question::kConsonant)
                return;
        }
        test::fail("no spin comes to a sum");
    }
    GameData data;
};

void testStart(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    Table table(stage.data);
    // Nothing happens before there's a round.
    table.press(kF1);
    table.pass(1000);
    CHECK(table.sounds.empty());
    table.start(1);
    CHECK(table.play.question() == Question::kStart);
    table.pass(60000);
    CHECK(table.play.question() == Question::kStart && table.sounds.empty());
    table.press('q');
    CHECK(table.play.question() == Question::kNone && table.sounds == "-");
    // Too early for this one.
    table.press(kF5);
    CHECK(table.waitForQuestion() == 64 && table.play.question() == Question::kMove);
    CHECK(table.play.round().current() == 1);
}

void testWheel(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    Table table(stage.data);
    table.begin();
    // One spin alone can't come to every wedge.
    std::set<int> seen;
    for (int spin = 0; spin < 200; ++spin) {
        const int seat = table.play.round().current();
        Player &player = table.players[size_t(seat)];
        player.score = 100;
        player.freeSpins = 0;
        table.pass(uint64_t(spin) * 7);
        CHECK(table.play.question() == Question::kMove);
        table.sounds.clear();
        table.press(kF1);
        table.waitForQuestion();
        const int wedge = table.wedge();
        const bool goesOn = table.play.round().current() == seat;
        const char last = table.sounds.back();
        seen.insert(std::min(wedge, 100));
        CHECK(table.sounds.starts_with("..."));
        if (wedge == kBankrupt)
            CHECK(player.score == 0 && !goesOn && last == 'x');
        else if (wedge == kLoseATurn)
            CHECK(player.score == 100 && !goesOn && last == 'x');
        else if (wedge == kFreeSpin)
            CHECK(player.freeSpins == 1 && goesOn && last == '!');
        else
            CHECK(goesOn && table.play.question() == Question::kConsonant && last == '.');
        if (table.play.question() == Question::kConsonant) {
            table.press('e');
            table.waitForQuestion();
        }
    }
    CHECK(seen == std::set<int>({kBankrupt, kLoseATurn, kFreeSpin, 100}));
}

void testConsonant(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    Table table(stage.data);
    stage.spinToSum(table);
    const int sum = table.wedge();
    table.press('5');
    table.press(kF1);
    CHECK(table.play.question() == Question::kConsonant);
    table.press('t');
    table.waitForQuestion();
    // Four of them, and the turn goes on.
    CHECK(table.players[0].score == sum * 4 && table.play.round().current() == 0);
    CHECK(table.play.question() == Question::kMove && !table.play.round().isUncalled('T'));

    // One that was called, one that isn't there, and a vowel: each costs the turn, and nothing else.
    for (const char letter : {'t', 'z', 'e'}) {
        while (table.play.question() != Question::kConsonant) {
            table.press(kF1);
            table.waitForQuestion();
        }
        const int seat = table.play.round().current();
        const int score = table.players[size_t(seat)].score;
        table.press(uint32_t(letter));
        CHECK(table.waitForQuestion() >= 200 && table.sounds.back() == 'x');
        CHECK(table.play.round().current() == (seat + 1) % 3 && table.players[size_t(seat)].score == score);
    }
    CHECK(table.play.round().isUncalled('E'));
}

void testVowel(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    Table table(stage.data);
    table.begin();
    table.press(kF3);
    CHECK(table.play.question() == Question::kMove); // it costs more than nothing
    table.players[0].score = 600;
    table.press(kF3);
    CHECK(table.waitForQuestion() == 32 && table.play.question() == Question::kVowel);
    CHECK(table.players[0].score == 350);
    table.press('t');
    CHECK(table.play.question() == Question::kVowel); // only a vowel will do
    table.press('i');
    table.waitForQuestion();
    CHECK(table.play.round().current() == 0 && table.players[0].score == 350);
    // Not there: the turn is lost, and what it cost.
    table.press(kF3);
    table.waitForQuestion();
    table.press('u');
    table.waitForQuestion();
    CHECK(table.play.round().current() == 1 && table.players[0].score == 100);
}

void testTime(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    Table table(stage.data);
    table.begin();
    table.sounds.clear();
    const uint64_t from = table.now;
    table.pass(9900);
    CHECK(table.sounds == "........." && table.play.question() == Question::kMove);
    table.pass(200);
    CHECK(table.sounds == "..........x" && table.play.question() == Question::kNone);
    table.waitForQuestion();
    CHECK(msToTicks(table.now - from) == 640 + 200 && table.play.round().current() == 1);

    // Looked at late, it has all happened, and at the same times.
    Table late(stage.data);
    late.begin();
    late.now = table.now;
    late.play.update(late.now);
    CHECK(late.play.round().current() == 1 && late.screen.surface().pixels == table.screen.surface().pixels);
}

void testSolve(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    Table table(stage.data);
    table.begin();
    table.press(kF5);
    CHECK(table.waitForQuestion() == 128 && table.play.question() == Question::kAnswer);
    table.type("totterits");
    table.press(key::kBackspace);
    table.press(key::kReturn);
    table.waitForQuestion();
    CHECK(table.sounds.back() == 'x' && table.play.round().current() == 1 && !table.play.round().solved());

    // One too many is left out, and one that was wrong is put right.
    table.press(kF5);
    table.waitForQuestion();
    table.press(key::kLeft);
    table.type("totteritxz");
    table.press(key::kDelete);
    table.press('s');
    table.press(key::kReturn);
    table.waitForQuestion();
    CHECK(table.play.over() && table.play.round().solved() && table.players[1].total == 200);
    CHECK(table.sounds.substr(table.sounds.size() - 2) == "*-");
    const Surface last = table.screen.surface();
    table.press(kF1);
    table.pass(60000);
    CHECK(table.screen.surface().pixels == last.pixels && table.play.over());

    // Half a minute to do it in.
    table.begin();
    table.press(kF5);
    table.waitForQuestion();
    table.pass(29900);
    CHECK(table.play.question() == Question::kAnswer);
    table.pass(200);
    CHECK(table.play.question() == Question::kNone && table.sounds.back() == 'x');
    table.waitForQuestion();
    CHECK(table.play.round().current() == 1);
}

void testFreeSpin(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    Table table(stage.data);
    table.begin();
    table.players[0].freeSpins = 1;
    table.pass(10100);
    table.waitForQuestion();
    CHECK(table.play.question() == Question::kFreeSpin && table.play.round().current() == 0);
    // It waits as long as it takes.
    table.press('x');
    table.pass(100000);
    CHECK(table.play.question() == Question::kFreeSpin);
    table.press('n');
    table.waitForQuestion();
    CHECK(table.players[0].freeSpins == 1 && table.play.round().current() == 1);

    table.players[1].freeSpins = 1;
    table.pass(10100);
    table.waitForQuestion();
    table.press('y');
    table.waitForQuestion();
    CHECK(table.players[1].freeSpins == 0 && table.play.round().current() == 1);
    CHECK(table.play.question() == Question::kMove);
}

void testLeft(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    Table table(stage.data);
    stage.spinToSum(table);
    for (const char letter : {'r', 's'}) {
        table.press(uint32_t(letter));
        table.waitForQuestion();
        // Whoever's turn it is, until the first player has a sum again.
        while (table.play.question() != Question::kConsonant || table.play.round().current()) {
            table.players[size_t(table.play.round().current())].freeSpins = 0;
            table.press(table.play.question() == Question::kMove ? kF1 : 'e');
            table.waitForQuestion();
        }
    }
    // Its last consonant: then vowels can be bought, but there's nothing to spin for.
    table.players[0].score = 500;
    table.press('t');
    table.sounds.clear();
    table.waitForQuestion();
    CHECK(table.sounds.ends_with("!!!!!") && table.play.question() == Question::kMove);
    table.press(kF1);
    CHECK(table.play.question() == Question::kMove);
    // Who can't pay for one has only the answer to give.
    table.pass(10100);
    CHECK(table.waitForQuestion() > 200 && table.play.question() == Question::kAnswer);
    CHECK(table.play.round().current() == 1);
}

void testComputer(const std::filesystem::path &tmp) {
    const Stage stage(tmp / "game");
    // It plays by itself, and the same however often it's looked at.
    std::string sounds;
    std::vector<uint8_t> last;
    Players players;
    for (const uint64_t every : {uint64_t(5), uint64_t(3700)}) {
        Table table(stage.data, {true, true, true});
        table.start(2);
        table.press(key::kSpace);
        for (int i = 0; i < 500000 && !table.play.over(); ++i)
            table.pass(every);
        CHECK(table.play.over() && table.play.round().solved());
        const int winner = table.play.round().current();
        CHECK(table.players[size_t(winner)].total >= kLeastWin);
        if (sounds.empty()) {
            sounds = table.sounds;
            last = table.screen.surface().pixels;
            players = table.players;
        }
        CHECK(table.sounds == sounds && table.screen.surface().pixels == last);
        for (size_t seat = 0; seat < players.size(); ++seat)
            CHECK(table.players[seat].total == players[seat].total);
    }
}

} // namespace

static const test::Suite kSuite("wof.unit.round", {{"its start", testStart},
                                                   {"the wheel", testWheel},
                                                   {"consonants", testConsonant},
                                                   {"vowels", testVowel},
                                                   {"the time", testTime},
                                                   {"solving", testSolve},
                                                   {"free spins", testFreeSpin},
                                                   {"what's left", testLeft},
                                                   {"the computer", testComputer}});
