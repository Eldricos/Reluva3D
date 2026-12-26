// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: Part 2's rules, on made-up rooms, and its saved games.

#include "common/bytes.h"
#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/formats/saves.h"
#include "engines/paganitzu/part2/rules.h"
#include "engines/paganitzu/part2/show.h"
#include "engines/paganitzu/part2/state.h"

#include "tests/engines/paganitzu/files.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::paganitzu;
using namespace reluva::paganitzu::part2;

namespace {

namespace thing = part2::thing;

constexpr int kQuietRoom = 5; // where nothing happens by itself
constexpr size_t kWords = 949;
constexpr size_t kHeader = 7;

/** Writes down what it's told, in short words, and keeps a clock. */
class Log : public Show {
public:
    std::string text;
    uint64_t now = 100;
    int dreamHalves = 0; ///< How many half steps Al dreams for.

    uint64_t tick() const override { return now; }
    void alSetsOff(int from) override { add("off", from); }
    void wallBreaks(int cell) override { add("breaks", cell); }
    void boulderMoves(int /*from*/, int to) override { add("boulder", to); }
    void boulderSinks(int /*from*/, int to) override { add("sinks", to); }
    void doorOpens() override { add("opens"); }
    void pointsWon(int points) override { add("points", points); }
    void lifeWon() override { add("life"); }
    void message(ProgramText which) override { add(which == ProgramText::kAmulets ? "amulets" : "shut"); }
    void cellsTurn(std::span<const int> cells) override { add("turn", int(cells.size())); }
    void leverMoves(int cell) override { add("lever", cell); }
    void burnerFlames(int cell, bool up) override { add(up ? "up" : "down", cell); }
    void burnerGoesOut(int cell) override { add("out", cell); }
    void alWithstands() override { add("stands"); }
    void alDies() override { add("dies"); }
    void hintFound(int room) override { add("hint", room); }
    void wallCloses(int cell) override { add("closes", cell); }
    void wallsSlide() override { add("slide"); }
    void alDreams(const std::function<bool()> &half) override {
        add("dreams");
        for (int i = 0; i < dreamHalves; ++i)
            if (!half())
                break;
    }
    void wayOutMoves() override { add("moves"); }

private:
    void add(const std::string &word) { text += (text.empty() ? "" : " ") + word; }
    void add(const std::string &word, int number) { add(word + std::to_string(number)); }
};

/** A room just started, with another after it, and Al led through it. */
class Played {
public:
    Played(int number, std::initializer_list<std::string_view> rows) : _rules(state, _rooms, log) {
        std::vector<Room> rooms(size_t(number) + 1);
        rooms.back() = test::makeRoom(rows, test::kThings2);
        if (number < kLastRoom)
            rooms.push_back(test::makeRoom({".A"}, test::kThings2));
        CHECK(!_rooms.read(test::makeBsave(test::makeRooms(rooms))));
        state.roomNumber = number;
        _rules.startRoom();
        told();
    }

    State state;
    Log log;

    Rules &rules() { return _rules; }

    /** Plays a pass for each letter, a step (U, D, L or R), none (.), or an amulet put down (A). */
    Outcome go(std::string_view steps) {
        Outcome outcome = Outcome::kGoesOn;
        for (const char letter : steps) {
            _rules.beginPass();
            if (letter == 'A')
                CHECK(_rules.useThing());
            outcome = _rules.firstHalf(stepOf(letter));
            log.now += 2;
            if (outcome == Outcome::kGoesOn)
                outcome = _rules.secondHalf(0);
            log.now += 2;
            if (outcome == Outcome::kGoesOn)
                outcome = _rules.endPass();
            if (outcome != Outcome::kGoesOn)
                break;
        }
        return outcome;
    }
    /** What has happened since the last time it was asked. */
    std::string told() { return std::exchange(log.text, {}); }
    /** Whether something with this name has. */
    bool heard(std::string_view what) { return told().find(what) != std::string::npos; }

private:
    static constexpr int kLastRoom = 20;

    static int stepOf(char letter) {
        return letter == 'U'   ? kStepUp
               : letter == 'D' ? kStepDown
               : letter == 'L' ? kStepLeft
               : letter == 'R' ? kStepRight
                               : 0;
    }

    Rooms _rooms;
    Rules _rules;
};

void testStart() {
    Played game(kQuietRoom, {"A.gkmv~^nTt", "KcwJjLlD"});
    const State &state = game.state;
    CHECK(state.al == 18 && state.exit == 41 && state.keys == 2 && state.gemCount == 1 && state.flowCount == 1);
    CHECK(state.bonus == 500 && state.amulets == 0 && state.lives == 4);
    CHECK(state.creatureCount == 6);
    CHECK(state.ceilingLevers[0] && !state.ceilingLevers[5] && state.floorLevers[0] && !state.floorLevers[5]);
    CHECK(state.floorBurners[0] && !state.floorBurners[5] && state.ceilingBurners[0] && !state.ceilingBurners[5]);
    // Creatures leave the cells they start in.
    CHECK(state.cell(35) == thing::kFloor && state.cell(36) == thing::kFloor);
}

void testThings() {
    Played game(kQuietRoom, {"ArgmvkG#", "#######D"});
    game.go("RRRR");
    CHECK(game.state.al == 22 && game.state.score == 70 && game.state.amulets == 1 && game.state.lives == 5);
    CHECK(game.heard("life"));
    game.go("R");
    CHECK(game.state.keys == 0 && game.state.cell(41) == thing::kOpenDoor && game.heard("opens"));
    game.go("RR");
    CHECK(game.told() == "breaks24 off23" && game.state.score == 130 && game.state.al == 24);
    game.go("R");
    CHECK(game.state.al == 24 && game.told().empty()); // a wall
}

void testWalls() {
    Played game(kQuietRoom, {"AKMVb."});
    game.go("RR");
    CHECK(game.state.keys == 0 && game.state.al == 19);
    game.go("RR");
    CHECK(game.state.amulets == 1);
    game.go("RR");
    CHECK(game.state.lives == 5);
    game.go("RR");
    CHECK(game.state.al == 22 && game.state.cell(22) == paganitzu::thing::kAlStands);
}

void testBoulders() {
    Played game(kQuietRoom, {"AO.~O#", "......"});
    game.go("RRR");
    // The lava takes the boulder, and stays.
    CHECK(game.told() == "boulder20 off18 sinks21 off19" && game.state.al == 20);
    CHECK(game.state.cell(21) == thing::kFirstLava);
    game.go("DRRU");
    CHECK(game.state.al == 38 && game.state.cell(22) == thing::kBoulder);
}

void testWayOut() {
    Played game(kQuietRoom, {"AD", "k"});
    game.go("R");
    CHECK(game.state.al == 18 && game.told() == "shut");
    CHECK(game.go("DUR") == Outcome::kRoomStarts);
    CHECK(game.state.roomNumber == kQuietRoom + 1 && game.state.al == 19);
    CHECK(game.state.score == 1509 && game.heard("points1499"));

    // After the tenth, a scene; and the program has started again.
    Played tenth(10, {"AD", "k"});
    CHECK(tenth.rules().enterCode(822) == Outcome::kGoesOn);
    CHECK(tenth.go("DUR") == Outcome::kMiddleScene && tenth.state.roomNumber == 11);
    tenth.state.step = kStepUp;
    tenth.rules().startAfterScene();
    CHECK(tenth.state.roomNumber == 11 && tenth.state.score == 1520 && tenth.state.al == 19 && tenth.state.step == 0);

    Played last(20, {"AD", "k"});
    CHECK(last.go("DUR") == Outcome::kWon && last.heard("points15500"));
}

void testLevers() {
    // The ceiling's levers work the floor's burners, and the floor's the ceiling's.
    Played game(kQuietRoom, {"TAL", "...", "..J", "^.."});
    game.go(".");
    CHECK(game.told() == "down68 up50 down68 up50");
    game.go("LR");
    CHECK(!game.state.ceilingLevers[0] && !game.state.floorLevers[0] && game.state.al == 19);
    CHECK(game.told() == "lever18 down68 out50 down68 lever20 out68");
    game.go(".");
    CHECK(game.told().empty() && !game.state.floorBurners[0] && !game.state.ceilingBurners[0]);
    game.go("L.");
    CHECK(game.heard("up50"));
}

void testFlames() {
    Played game(kQuietRoom, {"T##", ".A.", "^##"});
    CHECK(game.go("L") == Outcome::kDied && game.state.dead && game.state.cell(34) == thing::kFloor);
    // Everything goes on, the bonus and the flames too.
    const int bonus = game.state.bonus;
    CHECK(game.rules().playsOnDead());
    game.go("RRRR");
    CHECK(game.state.al == 34 && game.state.bonus < bonus);
    CHECK(game.rules().startAgain() && game.state.al == 35 && game.state.lives == 3 && !game.state.dead);

    Played unkillable(kQuietRoom, {"T##", ".A.", "^##"});
    unkillable.rules().enterCode(642);
    unkillable.go("L.");
    CHECK(!unkillable.state.dead && unkillable.state.al == 34);
}

void testCrawlers() {
    Played game(kQuietRoom, {"c..", ".#.", "...", "", "", "A"});
    const Creature &crawler = game.state.creatures[0];
    game.go("..");
    CHECK(crawler.cell == 20 && game.state.cell(20) == thing::kTail && game.state.cell(19) == thing::kTailEnd);
    CHECK(game.state.cell(18) == thing::kFloor);
    game.go("..");
    CHECK(crawler.cell == 52);

    // In a dead end it's stuck till a way opens, and its tail isn't one.
    Played stuck(kQuietRoom, {"c..b", "", "", "", "", "A"});
    stuck.go("....");
    CHECK(stuck.state.creatures[0].kind == Creature::Kind::kStuckCrawler && stuck.state.creatures[0].cell == 20);
    stuck.state.setCell(21, thing::kFloor);
    stuck.go(".");
    CHECK(stuck.state.creatures[0].kind == Creature::Kind::kCrawler && stuck.state.creatures[0].cell == 21);

    Played killed(kQuietRoom, {"c....A"});
    killed.go("......");
    CHECK(killed.state.dead && killed.state.creatures[0].kind == Creature::Kind::kNone && killed.heard("dies"));
}

void testWraiths() {
    // It turns back in a dead end, and moves the first lever it comes to.
    Played game(kQuietRoom, {"w..", "#t#", "", "", "", "A"});
    game.go("..");
    CHECK(game.state.ceilingLevers[5] && game.state.creatures[0].cell == 20);
    CHECK(game.state.cell(20) == thing::kWraith && game.state.cell(19) == thing::kFloor);
    game.go(".");
    CHECK(!game.state.ceilingLevers[5] && game.state.creatures[0].way == kStepLeft);

    Played last(20, {"w..", "", "", "", "", "A"});
    last.go(".");
    CHECK(last.state.creatures[0].cell == 19 && last.state.cell(19) == thing::kFloor);
}

void testAmulets() {
    Played game(kQuietRoom, {"#OgT", "bAm#", "~#.#", "##.#", "##.."});
    CHECK(!game.rules().useThing());
    game.go("RL");
    CHECK(game.state.amulets == 1);
    game.go("A");
    CHECK(game.state.amuletCell == 35 && game.state.amulets == 0 && !game.rules().useThing());
    game.go("RDDD");
    CHECK(game.state.amuletCell == 35 && game.state.al == 84);
    game.told();
    game.go("......");
    CHECK(game.heard("turn") && game.state.amuletCell == 0);
    // All but walls, levers and lava.
    CHECK(game.state.cell(19) == thing::kFloor && game.state.cell(20) == thing::kFloor);
    CHECK(game.state.cell(34) == thing::kFloor && game.state.cell(18) == 1 && game.state.cell(50) == thing::kFirstLava);

    // One sets off another, at once; and Al's too near.
    Played chain(kQuietRoom, {"mAm.m#"});
    chain.go("LR");
    chain.go("A..........");
    CHECK(chain.state.dead && chain.heard("dies"));
    CHECK(chain.state.cell(20) == thing::kFloor && chain.state.cell(22) == thing::kAmulet);

    Played unkillable(kQuietRoom, {"mAm"});
    unkillable.rules().enterCode(642);
    unkillable.go("LRA..........");
    CHECK(!unkillable.state.dead && unkillable.heard("stands") &&
          unkillable.state.cell(19) == paganitzu::thing::kAlStands);

    // A saved game's has lain long enough.
    Played loaded(kQuietRoom, {"mA...."});
    loaded.go("LA");
    loaded.go("RRR");
    CHECK(loaded.state.amuletCell);
    loaded.rules().resume();
    loaded.go(".");
    CHECK(!loaded.state.amuletCell);
}

void testHauntedAmulet() {
    Played game(4, {"hA....."});
    game.go("LA");
    game.go("RRRRR....");
    CHECK(game.state.creatureCount == 1 && game.state.creatures[0].kind == Creature::Kind::kWraith);
}

void testHints() {
    Played game(8, {"", "..............A", "b"});
    CHECK(game.state.al == 48);
    game.go(".");
    CHECK(game.told() == "hint8 points500" && game.state.score == 500 && game.state.hintStage == 1);
    game.go("..");
    CHECK(game.told().empty());

    Played amulets(3, {"Am."});
    amulets.go("RR.");
    CHECK(amulets.told() == "off18 amulets off19");
}

void testRoom6() {
    Played game(6, {"A...T.t"});
    game.go(".");
    CHECK(game.told().empty());
    game.go("RRRRR"); // against the first lever
    CHECK(!game.state.ceilingLevers[0] || game.state.events[0]);
    CHECK(game.state.cell(135) == thing::kLastWall && game.heard("closes135"));
    const int before = game.state.creatureCount;
    game.state.ceilingLevers[5] = true;
    game.go("..........");
    CHECK(game.state.creatureCount > before && game.state.events[0] == 12);
}

void testLeversOfRooms() {
    Played masks(11, {"Agg.gl"});
    masks.state.floorLevers[5] = true;
    masks.go("..");
    CHECK(masks.told() == "turn3" && masks.state.cell(19) == thing::kMask && masks.state.masksDealt);

    Played wayOut(17, {"A"});
    wayOut.state.floorLevers[5] = true;
    wayOut.go("..");
    CHECK(wayOut.told() == "moves" && wayOut.state.exit == 178 && wayOut.state.cell(178) == thing::kDoor);

    Played sixteen(16, {"Ar.mgOLl"});
    State &state = sixteen.state;
    state.floorLevers = {true, true};
    sixteen.go(".");
    CHECK(sixteen.told().empty());
    state.floorLevers[0] = false;
    sixteen.go(".");
    CHECK(state.cell(19) == 1);
    state.floorLevers[1] = false;
    sixteen.go(".");
    CHECK(state.cell(19) == thing::kRubble && state.cell(20) == thing::kBoulder);
    state.floorLevers[6] = true;
    sixteen.go(".");
    CHECK(state.cell(22) == 3 && state.cell(20) == 1);
}

void testLastLeverOfRoom16() {
    Played shut(16, {"A.r"});
    shut.state.floorLevers = {true, true, false, false, false, true};
    shut.go(".");
    CHECK(shut.state.events[2] == 3 && shut.state.cell(19) == thing::kFloor);

    Played open(16, {"A.r.O"});
    open.state.floorLevers = {true, true, false, false, false, true};
    open.state.setCell(33, thing::kOpenDoor);
    open.go(".");
    CHECK(open.state.cell(19) == thing::kGem && open.state.cell(20) == thing::kGem);
    open.go("R.");
    CHECK(open.state.score == 50 && open.state.cell(18) == thing::kBoulder);
}

void testDream() {
    Played game(15, {"", "", "", "", "", "..............", "...A.........."});
    game.state.setCell(120, paganitzu::thing::kAlStands);
    game.state.setCell(117, thing::kFloor);
    game.state.al = 120;
    game.state.ceilingLevers[9] = true;
    game.log.dreamHalves = 3;
    game.go(".");
    CHECK(game.told() == "slide" && game.state.cell(100) == thing::kLastWall && game.state.cell(125) == thing::kFloor);
    game.go("R");
    CHECK(game.told() == "off120 dreams" && game.state.al == 120 && game.state.events[0] == 2);
    game.go("R");
    CHECK(game.state.al == 121 && !game.heard("dreams"));
}

/** A game some way into a room, with some of everything. */
void playMidway(Played &game) {
    game.go("RRA.");
    game.state.score = 654321;
    game.state.lives = 23;
}

void testSaving() {
    Played game(kQuietRoom, {"Amgk.~", "c.w.#", "^JTtLl"});
    playMidway(game);
    const std::vector<uint8_t> file = game.state.save();
    CHECK(file.size() == kHeader + kWords * 2);
    const auto word = [&](size_t at) { return readLE16(&file[kHeader + at * 2]); };
    CHECK(word(1) == game.state.al && word(3) == kQuietRoom && word(7) == 1 && word(12) == 6 && word(15) == 2);
    CHECK(word(945) == game.state.amuletCell && word(948) == game.state.passes);
    SavedGame seen;
    CHECK(!readSavedGame(file, 2, seen));
    CHECK(seen.roomNumber == kQuietRoom && seen.player == game.state.al - 1 && seen.score == 654321);

    State read;
    CHECK(!read.load(file) && read.save() == file);
    CHECK(read.lives == 23 && read.creatureCount == game.state.creatureCount && read.ceilingLevers[0]);
    CHECK(read.creatures[0].was == game.state.creatures[0].was &&
          read.creatures[0].tail == game.state.creatures[0].tail);
    CHECK(read.load(std::span(file).first(file.size() - 2)) && read.score == 654321);
}

// Whatever a word of the file holds, it's refused, or the game plays on.
void testDamaged() {
    Played game(kQuietRoom, {"Amgk.~", "c.w.#", "^JTtLl"});
    playMidway(game);
    const std::vector<uint8_t> good = game.state.save();
    for (size_t at = 0; at < kWords; ++at)
        for (const int value : {-32768, -1, 0, 1, 100, 193, 32767}) {
            std::vector<uint8_t> file = good;
            file[kHeader + at * 2] = uint8_t(value);
            file[kHeader + at * 2 + 1] = uint8_t(value >> 8);
            if (game.state.load(file))
                continue;
            game.rules().resume();
            game.go("RL..D.U..");
            game.rules().flow();
            CHECK(isCell(game.state.al));
        }
}

} // namespace

static const reluva::test::Suite
    kSuite("paganitzu.unit.part2_rules",
           {
               {"a room's start", [](const std::filesystem::path &) { testStart(); }},
               {"things", [](const std::filesystem::path &) { testThings(); }},
               {"walls", [](const std::filesystem::path &) { testWalls(); }},
               {"boulders", [](const std::filesystem::path &) { testBoulders(); }},
               {"the way out", [](const std::filesystem::path &) { testWayOut(); }},
               {"levers", [](const std::filesystem::path &) { testLevers(); }},
               {"flames", [](const std::filesystem::path &) { testFlames(); }},
               {"crawlers", [](const std::filesystem::path &) { testCrawlers(); }},
               {"wraiths", [](const std::filesystem::path &) { testWraiths(); }},
               {"amulets", [](const std::filesystem::path &) { testAmulets(); }},
               {"a haunted amulet", [](const std::filesystem::path &) { testHauntedAmulet(); }},
               {"hints", [](const std::filesystem::path &) { testHints(); }},
               {"room 6", [](const std::filesystem::path &) { testRoom6(); }},
               {"levers of rooms 11, 16 and 17", [](const std::filesystem::path &) { testLeversOfRooms(); }},
               {"room 16's last lever", [](const std::filesystem::path &) { testLastLeverOfRoom16(); }},
               {"Al's dream", [](const std::filesystem::path &) { testDream(); }},
               {"saving", [](const std::filesystem::path &) { testSaving(); }},
               {"damaged saved games", [](const std::filesystem::path &) { testDamaged(); }},
           });
