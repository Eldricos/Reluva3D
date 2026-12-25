// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune around its rounds, from the title to leaving, with files
// made up here. That it goes as the original does is checked with its own
// files, by hand: docs/engines/wof/TESTING.md.

#include "engines/wof/game/game.h"

#include "common/events.h"
#include "engines/wof/game/keys.h"
#include "engines/wof/game/rules.h"
#include "tests/engines/wof/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::wof;

namespace {

GameData dataIn(const std::filesystem::path &folder) {
    test::makeWof(folder);
    GameData data;
    CHECK(!data.open(folder));
    return data;
}

// '.' is Return and '<' is Backspace.
uint32_t keyFor(char c) {
    if (c >= 'A' && c <= 'Z')
        c = char(c - 'A' + 'a');
    return c == '.' ? key::kReturn : c == '<' ? key::kBackspace : uint32_t(c);
}

// A clock and a keyboard, for the whole game or a part of it.
template<typename Played>
struct Desk {
    void press(uint32_t key) { played().handleKey(key, now); }
    void type(const std::string &keys) {
        for (const char c : keys)
            press(keyFor(c));
    }
    void pass(uint64_t ms) { played().update(now += ms); }
    // Until something is asked, which has to be this.
    void waitFor(Question question) {
        for (int i = 0; i < 100000 && played().question() == Question::kNone && !played().left(); ++i)
            pass(5);
        if (played().question() != question)
            test::fail("asked " + std::to_string(int(played().question())) + ", not " + std::to_string(int(question)));
    }

    Played &played() { return static_cast<Played &>(*this); }

    std::string sounds;
    uint64_t now = 1000;
};

struct Machine : Desk<Machine> {
    explicit Machine(const GameData &data)
        : puzzles(data.puzzles), champions(data.champions), game(data, test::soundsTo(sounds),
                                                                 {[this](const Puzzles &kept) {
                                                                      puzzles = kept;
                                                                      saved += 'p';
                                                                  },
                                                                  [this](const std::vector<Champion> &kept) {
                                                                      champions = kept;
                                                                      saved += 'c';
                                                                  }}) {}

    void handleKey(uint32_t key, uint64_t nowMs) { game.handleKey(key, nowMs); }
    void update(uint64_t nowMs) { game.update(nowMs); }
    Question question() const { return game.question(); }
    bool left() const { return game.left(); }

    // To the first round, with people called A, B and C.
    void begin(int people) {
        game.start(now);
        waitFor(Question::kTitle);
        press(key::kSpace);
        seat(people);
    }
    void seat(int people) {
        CHECK(question() == Question::kPeople);
        press(key::kF1 + uint32_t(people - 1) * 2);
        for (int person = 0; person < people; ++person) {
            if (question() == Question::kReturning)
                press(kF3);
            CHECK(question() == Question::kName);
            type(std::string(1, char('a' + person)) + '.');
        }
        CHECK(question() == Question::kStart);
    }
    // The next three rounds, each solved by a player: the ones before give a wrong answer.
    void playRounds(const std::array<int, 3> &solvers) {
        for (int round = 0; round < 3; ++round) {
            CHECK(question() == Question::kStart);
            press(key::kSpace);
            waitFor(Question::kMove);
            for (int seat = round; seat != solvers[size_t(round)]; seat = (seat + 1) % 3) {
                press(kF5);
                waitFor(Question::kAnswer);
                type("q.");
                waitFor(Question::kMove);
            }
            press(kF5);
            waitFor(Question::kAnswer);
            type(answer(round) + '.');
            waitFor(round < 2 ? Question::kStart : Question::kAfterRounds);
        }
    }
    // A puzzle of the first game's, without its `called` letters: it's the first that's played.
    static std::string answer(int puzzle, const std::string &called = {}) {
        const std::string name(1, char('A' + puzzle));
        std::string all;
        for (const char c : "PUZZLENUMBER" + name + "ITSMADEUP")
            if (called.find(c) == std::string::npos)
                all += c;
        return all;
    }

    // As they were last saved, and what has been, in order.
    Puzzles puzzles;
    std::vector<Champion> champions;
    std::string saved;
    Game game;
};

struct Newcomers : Desk<Newcomers> {
    Newcomers(const GameData &data, std::vector<Champion> list)
        : champions(std::move(list)), stage(data, test::soundsTo(sounds)), players(stage, champions) {
        stage.flow.begin(now, [this] { players.start([this] { done = true; }); });
    }

    void handleKey(uint32_t key, uint64_t nowMs) { stage.flow.handleKey(key, nowMs); }
    void update(uint64_t nowMs) { stage.flow.update(nowMs); }
    Question question() const { return stage.flow.question(); }
    bool left() const { return stage.flow.left(); }
    const Player &seat(size_t i) const { return stage.players[i]; }

    std::vector<Champion> champions;
    Stage stage;
    NewPlayers players;
    bool done = false;
};

struct BonusTable : Desk<BonusTable> {
    explicit BonusTable(const GameData &data) : stage(data, test::soundsTo(sounds)), bonus(stage) {
        stage.players = {Player{"ANN", false, 300, 600, 1}, Player{"BO", false, 200, 0, 2}, Player{"CY", true}};
    }
    void start(const Puzzle &puzzle) {
        over = false;
        stage.flow.begin(now, [this, puzzle] { bonus.start(puzzle, 0, [this] { over = true; }); });
        CHECK(question() == Question::kPrize);
    }
    void finish() {
        for (int i = 0; i < 100000 && !over; ++i)
            pass(5);
        CHECK(over);
    }

    void handleKey(uint32_t key, uint64_t nowMs) { stage.flow.handleKey(key, nowMs); }
    void update(uint64_t nowMs) { stage.flow.update(nowMs); }
    Question question() const { return stage.flow.question(); }
    bool left() const { return stage.flow.left(); }

    Stage stage;
    BonusPlay bonus;
    bool over = false;
};

const Puzzle kPuzzle = {0, {"   TOTTER    ", "             ", "   IT'S      ", "             "}};

void testTitle(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    Machine machine(data);
    machine.game.start(machine.now);
    CHECK(machine.sounds == "T" && machine.question() == Question::kNone);
    machine.waitFor(Question::kTitle);
    const uint64_t whole = machine.now;
    machine.pass(100000);
    machine.press('x');
    CHECK(machine.sounds == "T-" && machine.question() == Question::kPeople);

    // A key while its letters are turned cuts it short, once the hostess has left.
    Machine hasty(data);
    hasty.game.start(hasty.now);
    hasty.pass(500);
    hasty.press('x');
    CHECK(hasty.question() == Question::kNone);
    hasty.waitFor(Question::kPeople);
    CHECK(hasty.now < whole && hasty.sounds == "T-");
}

void testNames(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    Newcomers people(data, {});
    people.stage.players[1].freeSpins = 2;
    people.type("2x.");
    people.press(key::kF1 + 1);
    CHECK(people.question() == Question::kPeople);
    people.press(kF3);
    // Nobody can have been here before.
    CHECK(people.question() == Question::kName);

    // No name begins with a mark, and none has nothing in it.
    people.type("..<5-");
    CHECK(people.question() == Question::kName);
    const Surface empty = people.stage.screen.surface();
    people.type("ab<<");
    CHECK(people.stage.screen.surface().pixels == empty.pixels);
    // Ten letters, of which the last can't be a space.
    people.type("mary anne  xyz.");
    CHECK(people.seat(0).name == "MARY ANNEX" && people.question() == Question::kName);
    people.type("bob");
    people.press(key::kDelete);
    people.press(key::kLeft);
    people.type("y.");
    CHECK(people.done && people.seat(1).name == "BY" && !people.seat(1).computer && people.seat(2).computer);
    // Free spins are the seat's.
    CHECK(people.seat(1).freeSpins == 2 && people.seat(1).visits == 0);
}

void testComputerNames(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    // Whichever the draw begins with, nobody is called as another is.
    std::set<std::string> seen;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        for (const char *name : {"pa", "pb", "pn"}) {
            Newcomers people(data, {});
            people.stage.chance.seed = seed;
            people.press(kF1);
            people.type(std::string(name) + '.');
            CHECK(people.done);
            const std::set<std::string> names = {people.seat(0).name, people.seat(1).name, people.seat(2).name};
            CHECK(names.size() == 3);
            seen.insert(people.seat(1).name);
        }
    }
    CHECK(seen.size() == data.program.computerNames.size());
}

void testReturning(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    Newcomers people(data, {{"ANN", 3, 900}, {"BO", 2, 800}, {"CY", 1, 700}});
    people.press(kF5);
    people.press('x');
    CHECK(people.question() == Question::kReturning);
    people.press(kF1);
    CHECK(people.question() == Question::kChampion);
    const Surface first = people.stage.screen.surface();
    // Round from the first to the last, and back.
    people.press(key::kUp);
    people.press(key::kDown);
    CHECK(people.stage.screen.surface().pixels == first.pixels);
    people.press(key::kUp);
    people.press(key::kReturn);
    CHECK(people.seat(0).name == "CY" && people.seat(0).visits == 1 && people.seat(0).winnings == 700);
    CHECK(people.champions.size() == 2);

    // Not there after all.
    people.press(kF1);
    people.press(kF1);
    CHECK(people.question() == Question::kName);
    people.type("dee.");
    CHECK(people.champions.size() == 2 && people.seat(1).visits == 0);
    people.press(kF1);
    people.press(key::kDown);
    people.press(key::kReturn);
    CHECK(people.done && people.seat(2).name == "BO" && people.champions.size() == 1);
}

void testPrize(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    BonusTable table(data);
    table.start(kPuzzle);
    const Surface first = table.stage.screen.surface();
    for (int prize = 0; prize < kPrizes; ++prize)
        table.press(key::kDown);
    CHECK(table.stage.screen.surface().pixels == first.pixels);
    table.press(key::kUp);
    table.press(key::kReturn);
    CHECK(table.question() == Question::kBonusConsonants);

    // Five different ones, neither more nor less, and no vowel.
    table.type("tartsl.q<<nzb.");
    CHECK(table.question() == Question::kBonusVowel);
    table.type(".t<.");
    CHECK(table.question() == Question::kBonusVowel);
    table.type("ei.");
    table.waitFor(Question::kAnswer);
    CHECK(table.sounds.find("!!") != std::string::npos);

    // T, R, S and I are shown.
    table.type("oe.");
    table.finish();
    CHECK(table.stage.players[0].total == 600 + kPrizeWorth[3] && table.sounds.ends_with("*-"));
    for (const Player &player : table.stage.players)
        CHECK(!player.score && !player.freeSpins);
}

void testBonusLost(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    BonusTable table(data);
    table.start(kPuzzle);
    table.type(".zxqjk.");
    table.type("u.");
    table.waitFor(Question::kAnswer);
    table.type("no.");
    table.finish();
    CHECK(table.stage.players[0].total == 600 && table.stage.players[1].freeSpins == 2);
    CHECK(table.sounds.ends_with("x"));
    const Surface lost = table.stage.screen.surface();

    // Too late is the same in the end.
    table.sounds.clear();
    table.start(kPuzzle);
    table.type(".zxqjk.");
    table.type("u.");
    table.waitFor(Question::kAnswer);
    table.pass(29900);
    CHECK(table.question() == Question::kAnswer);
    table.finish();
    CHECK(table.stage.players[0].total == 600 && table.sounds.ends_with(".x"));
    CHECK(std::equal(lost.pixels.begin() + ptrdiff_t(100) * lost.w, lost.pixels.end(),
                     table.stage.screen.surface().pixels.begin() + ptrdiff_t(100) * lost.w));
}

void testBonusShown(const std::filesystem::path &tmp) {
    // Six letters can be all there are: nothing is asked, and it's won.
    const GameData data = dataIn(tmp / "game");
    BonusTable table(data);
    table.start({0, {"   TRASH     ", "             ", "     LAST    ", "             "}});
    table.type(".trshl.");
    table.type("a.");
    table.finish();
    CHECK(table.stage.players[0].total == 600 + kPrizeWorth[0] && table.sounds.ends_with("*-"));
}

void testWholeGame(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    Machine machine(data);
    machine.begin(3);
    // The second game was played before.
    CHECK(!data.puzzles.used(0) && machine.puzzles.used(0) && machine.puzzles.used(1));
    CHECK(machine.saved == "p" && machine.game.isPuzzleOpen());
    machine.playRounds({0, 0, 0});
    CHECK(machine.game.players()[0].total == 3 * kLeastWin && !machine.game.isPuzzleOpen());
    machine.press('x');
    CHECK(machine.question() == Question::kPrize && machine.game.isPuzzleOpen());
    machine.type(".tnrsl.");
    machine.type("e.");
    machine.waitFor(Question::kAnswer);
    machine.type(Machine::answer(3, "TNRSLE") + '.');
    machine.waitFor(Question::kAgain);
    CHECK(machine.saved == "pc" && !machine.game.isPuzzleOpen());
    const auto &champions = machine.champions;
    CHECK(champions.size() == 1 && champions[0].name == "A" && champions[0].visits == 1);
    CHECK(champions[0].winnings == 3 * kLeastWin + kPrizeWorth[0]);

    // The list, once, then another game; all were played, so they start again.
    const Surface before = machine.game.screen();
    machine.press(key::kSpace);
    CHECK(machine.question() == Question::kAgain && machine.game.screen().pixels != before.pixels);
    const Surface list = machine.game.screen();
    machine.press(key::kSpace);
    CHECK(machine.game.screen().pixels == list.pixels);
    machine.press('a');
    machine.press(kF1);
    CHECK(machine.question() == Question::kReturning);
    machine.press(kF1);
    machine.press(key::kReturn);
    CHECK(machine.question() == Question::kStart);
    CHECK(machine.game.players()[0].name == "A" && machine.game.players()[0].winnings == champions[0].winnings);
    CHECK(machine.puzzles.used(0) != machine.puzzles.used(1));
    // Who's playing is on the list until they've won.
    CHECK(champions.size() == 1 && !machine.game.players()[0].total && machine.saved == "pcp");
}

void testTie(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    Machine machine(data);
    machine.begin(3);
    machine.playRounds({0, 1, 2});
    machine.press('x');
    CHECK(machine.question() == Question::kAfterRounds);
    machine.press('x');
    CHECK(machine.question() == Question::kPeople && machine.saved == "p");
}

void testNoPlace(const std::filesystem::path &tmp) {
    // Ten are richer than who wins, and one of them plays and loses.
    test::makeWof(tmp / "game");
    std::vector<Champion> rich;
    for (int i = 0; i < 10; ++i)
        rich.push_back({"R" + std::string(1, char('A' + i)), 1, 90000 - i});
    test::writeBytes(tmp / "game" / "CLIST.DAT", writeChampions(rich));
    GameData data;
    CHECK(!data.open(tmp / "game"));
    const auto play = [](Machine &machine, bool withOne) {
        machine.game.start(machine.now);
        machine.waitFor(Question::kTitle);
        machine.press(key::kSpace);
        machine.press(kF5);
        machine.press(kF3);
        machine.type("a.");
        machine.press(kF3);
        machine.type("b.");
        if (withOne) {
            machine.press(kF1);
            machine.press(key::kReturn);
        } else {
            machine.press(kF3);
            machine.type("c.");
        }
        machine.playRounds({0, 0, 0});
        machine.type("x.zxqjk.");
        machine.type("u.");
        machine.waitFor(Question::kAnswer);
        machine.type("no.");
        machine.waitFor(Question::kAgain);
    };
    Machine none(data);
    play(none, false);
    CHECK(none.champions.size() == 10 && none.champions[9].name == "RJ" && none.saved == "p");
    // Their place is free for the winner.
    Machine one(data);
    play(one, true);
    CHECK(one.champions.size() == 10 && one.champions[0].name == "RB");
    CHECK(one.champions[9].name == "A" && one.champions[9].winnings == 3 * kLeastWin);
}

void testComputerWins(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    Machine machine(data);
    machine.begin(1);
    // The person never knows the answer.
    for (int i = 0; i < 1000 && machine.question() != Question::kAfterRounds; ++i) {
        machine.type(machine.question() == Question::kAnswer ? "q." : " ");
        machine.press(kF5);
        machine.pass(1000);
        while (machine.question() == Question::kNone)
            machine.pass(5);
    }
    const auto winner = winnerOf(machine.game.players());
    CHECK(winner && *winner > 0);
    machine.press('x');
    // Saved, though there's nobody on it.
    CHECK(machine.question() == Question::kAgain && machine.champions.empty() && machine.saved == "pc");
    for (const Player &player : machine.game.players())
        CHECK(!player.score);
    machine.press('e');
    CHECK(machine.left());
}

void testLeaving(const std::filesystem::path &tmp) {
    const GameData data = dataIn(tmp / "game");
    Machine machine(data);
    machine.begin(3);
    // It's a key like any other to what's asked.
    machine.press(key::kEnd);
    CHECK(machine.question() == Question::kNone);
    machine.waitFor(Question::kMove);
    const Surface before = machine.game.screen();
    machine.press(key::kEnd);
    CHECK(machine.question() == Question::kMove && machine.game.screen().pixels == before.pixels);
    // While something is shown, it's asked about once that's over.
    machine.press(kF5);
    machine.sounds.clear();
    machine.press(key::kEnd);
    machine.waitFor(Question::kLeave);
    CHECK(machine.sounds == "-");
    const Surface asked = machine.game.screen();
    machine.pass(100000);
    machine.press('n');
    CHECK(machine.question() == Question::kAnswer && machine.game.screen().pixels != asked.pixels);
    // Any other is thrown away.
    machine.type("q.xyz");
    machine.press(key::kEnd);
    machine.waitFor(Question::kLeave);
    machine.press(key::kEnd);
    CHECK(machine.left());
    const Surface last = machine.game.screen();
    machine.press('n');
    machine.pass(10000);
    CHECK(machine.left() && machine.game.screen().pixels == last.pixels);
}

} // namespace

static const test::Suite kSuite("wof.unit.game", {{"the title", testTitle},
                                                  {"names", testNames},
                                                  {"the computer's names", testComputerNames},
                                                  {"returning champions", testReturning},
                                                  {"the bonus round", testPrize},
                                                  {"a prize lost", testBonusLost},
                                                  {"a bonus puzzle shown whole", testBonusShown},
                                                  {"a whole game", testWholeGame},
                                                  {"a tie", testTie},
                                                  {"no place on the list", testNoPlace},
                                                  {"a computer's player winning", testComputerWins},
                                                  {"leaving", testLeaving}});
