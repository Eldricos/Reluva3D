// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: Part 1's rules, on made-up rooms.

#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/part1/rules.h"
#include "engines/paganitzu/part1/show.h"
#include "engines/paganitzu/part1/state.h"

#include "tests/engines/paganitzu/files.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

using namespace reluva;
using namespace reluva::paganitzu;
using namespace reluva::paganitzu::part1;

namespace {

namespace thing = part1::thing;

constexpr int kQuietRoom = 3; // where nothing happens by itself

/** Writes down what it's told, in short words. */
class Log : public Show {
public:
    std::string text;
    bool alIsHalfWay = false;
    std::vector<int> left; ///< The points each time some have gone into the score.

    void alSetsOff(int from) override {
        alIsHalfWay = true;
        add("off", from);
    }
    void wallBreaks(int cell) override { add("breaks", cell); }
    void boulderMoves(int /*from*/, int to) override { add("boulder", to); }
    void boulderSinks(int /*from*/, int to) override { add("sinks", to); }
    void doorOpens() override { add("opens"); }
    void padMovesAl(int from) override { add("pad", from); }
    void wigFlies(int cell) override { add("wig", cell); }
    void pointsWon(int points) override { add("points", points); }
    void pointsLeft(int points) override { left.push_back(points); }
    void lifeWon() override { add("life"); }
    void sound(SoundEffect effect) override {
        if (effect == SoundEffect::kGem)
            add("gem");
    }
    void alDies(Death death) override { add("dies", int(death)); }
    void pipeBreaks() override { add("pipe"); }
    void alArrives() override { alIsHalfWay = false; }
    void wallCrushesAl() override { add(alIsHalfWay ? "crushes too soon" : "crushes"); }
    void wallsOpen() override { add("walls"); }
    void message(int number) override { add("message", number); }
    void message(ProgramText which) override { add("text", int(which)); }
    void messageInMiddle(int number) override { add("middle", number); }
    void inscriptionFound(int number) override { add("inscription", number); }

private:
    void add(const std::string &word) { text += (text.empty() ? "" : " ") + word; }
    void add(const std::string &word, int number) { add(word + std::to_string(number)); }
};

/** A room just started, with another after it, and Al led through it. */
class Played {
public:
    Played(int number, std::initializer_list<std::string_view> rows) : _rules(state, _rooms, log, 1) {
        std::vector<Room> rooms(size_t(number) + 1);
        rooms.back() = test::makeRoom(rows);
        if (number < kLastRoom)
            rooms.push_back(test::makeRoom({".A"}));
        CHECK(!_rooms.read(test::makeBsave(test::makeRooms(rooms))));
        state.roomNumber = number;
        _rules.startRoom();
        log.text.clear();
    }

    State state;
    Log log;

    Rules &rules() { return _rules; }

    /** Plays a pass for each letter, a step (U, D, L or R) or none (.), as long as the room goes on. */
    Outcome go(std::string_view steps) {
        Outcome outcome = Outcome::kGoesOn;
        for (const char letter : steps) {
            _rules.beginPass();
            outcome = _rules.firstHalf(stepOf(letter));
            if (outcome == Outcome::kGoesOn)
                outcome = _rules.secondHalf(0);
            if (outcome == Outcome::kGoesOn)
                outcome = _rules.endPass();
            if (outcome != Outcome::kGoesOn)
                break;
        }
        return outcome;
    }
    /** What has happened since the last time it was asked. */
    std::string told() { return std::exchange(log.text, {}); }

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
    Played room(kQuietRoom, {"A.kgg", "k.~~~", "D.pqp", "Z^###"});
    const State &state = room.state;
    CHECK(state.al == 18 && state.cell(18) == thing::kAl && state.exit == 50 && state.keys == 2);
    CHECK(state.bonus == 500 && state.looksRight && !state.dark && !state.dead);
    // The lists are in the order the room appears in.
    CHECK(state.gemCount == 2 && state.gems[0] == 22 && state.gems[1] == 21);
    CHECK(state.flowCount == 3 && state.flows[0] == 36 && state.flows[1] == 38 && state.flows[2] == 37);
    CHECK(state.creatureCount == 2 && state.creatures[0].kind == Creature::Kind::kSnake);
    CHECK(state.creatures[1].kind == Creature::Kind::kSpikes && state.creatures[1].cell == 67);
    CHECK(state.pads[0].first == 52 && state.pads[0].second == 54 && state.pads[1].first == 53);
    CHECK(state.cell(52) == thing::kFloor && state.cell(0) == 1 && state.cell(193) == 1);
}

void testSteps() {
    Played room(kQuietRoom, {"A..", "#.r"});
    const State &state = room.state;
    // Two halves to a step, and what he's told in the second doesn't count.
    CHECK(room.rules().firstHalf(kStepRight) == Outcome::kGoesOn);
    CHECK(room.rules().alIsHalfWay() && state.al == 19);
    CHECK(room.rules().secondHalf(kStepRight) == Outcome::kGoesOn);
    CHECK(!room.rules().alIsHalfWay() && state.al == 19 && state.cell(18) == thing::kFloor);
    CHECK(state.cell(19) == thing::kAlStands);
    room.told();
    room.go("DRU");
    CHECK(state.al == 20 && room.told() == "off19 off35 off36" && state.cell(36) == thing::kFloor);
    room.go("RUL");
    CHECK(state.al == 19 && room.told() == "off20" && !state.looksRight);
    CHECK(state.bonus == 498 && state.passes == 0);
}

void testThings() {
    Played room(kQuietRoom, {"AkgGb.", "k#####", "D#####"});
    const State &state = room.state;
    room.go("RR");
    CHECK(state.al == 20 && state.keys == 1 && state.score == 10 + 50);
    room.go("R");
    CHECK(state.al == 20 && state.cell(21) == thing::kGem);
    room.go("RRR");
    CHECK(state.al == 22 && state.score == 60 + 50 && state.cell(21) == thing::kFloor);
    CHECK(room.told() == "off18 gem off19 breaks21 gem off20 breaks22 off21");
    CHECK(state.cell(50) == thing::kDoor);
    room.go("LLLLD");
    CHECK(state.al == 34 && state.keys == 0 && state.cell(50) == thing::kOpenDoor);
}

void testDoor() {
    Played room(kQuietRoom, {"AD", "k#"});
    const State &state = room.state;
    room.go("R");
    CHECK(room.told() == "text" + std::to_string(int(ProgramText::kDoorShut)) && state.al == 18);
    // The third pass takes a point off the bonus.
    CHECK(room.go("DUR") == Outcome::kRoomStarts);
    CHECK(room.told() == "opens off18 off34 points1499");
    CHECK(state.roomNumber == kQuietRoom + 1 && state.al == 19 && state.score == 10 + 1499 && state.bonus == 500);
    CHECK(state.lives == 4 && state.keys == 0);
}

void testLastRoom() {
    Played room(20, {"AD", "k#"});
    room.state.hair = Hair::kBald;
    CHECK(room.go("DUR") == Outcome::kWon);
    CHECK(room.told() ==
          "opens off18 off34 text" + std::to_string(int(ProgramText::kHairGrows)) + " points15500 life life");
    // A thousand comes along unseen as the count passes 10,000.
    CHECK(room.state.score == 10 + 16500);
    const std::vector<int> &left = room.log.left;
    const auto passed = std::ranges::find(left, 10005);
    CHECK(left.end() - passed > 30 && passed[1] == 970 && passed[28] == 25 && passed[29] == 9990);
}

void testBoulders() {
    Played room(kQuietRoom, {"AO..", "O.O~", "~.#."});
    State &state = room.state;
    room.go("RRR");
    CHECK(state.al == 20 && state.cell(21) == thing::kBoulder);
    CHECK(room.told() == "boulder20 off18 boulder21 off19");
    room.go("LDR");
    CHECK(state.al == 36 && state.cell(37) == thing::kFloor && room.told() == "off20 off19 sinks37 off35");
    // In a creature's cell though it's empty, no boulder goes, and Al steps on the spot.
    state.setCell(37, thing::kBoulder);
    state.setCell(38, thing::kFloor);
    state.creatures[0] = {.kind = Creature::Kind::kSnake, .cell = 38};
    room.go("R");
    CHECK(state.al == 36 && state.cell(37) == thing::kBoulder && room.told() == "off36");
}

void testBouldersAtTheEdge() {
    Played room(kQuietRoom, {"............AO", "O"});
    State &state = room.state;
    // The last column's water swallows any number.
    state.setCell(32, thing::kFirstWater);
    room.go("R");
    CHECK(state.al == 31 && state.cell(32) == thing::kFirstWater && room.told() == "sinks32 off30");
    // The top row's takes none.
    state.setCell(2, thing::kFirstWater);
    state.setCell(18, thing::kBoulder);
    state.setCell(31, thing::kFloor);
    state.setCell(34, thing::kAlStands);
    state.al = 34;
    room.go("U");
    CHECK(state.al == 34 && state.cell(18) == thing::kBoulder && room.told().empty());
}

void testSpider() {
    // It keeps to its side, down as it goes right, and so goes round and round.
    Played room(kQuietRoom, {"S..", "...", "...", "###", "A"});
    const State &state = room.state;
    std::string way;
    for (int i = 0; i < 9; ++i) {
        way += std::to_string(state.creatures[0].cell) + " ";
        room.go(".");
    }
    CHECK(way == "50 51 52 36 20 19 18 34 50 ");
    CHECK(state.cell(state.creatures[0].cell) == thing::kSpider);
}

void testTrappedSpider() {
    Played room(kQuietRoom, {"#O###", "#s###", "#r###", "#####", "A"});
    const State &state = room.state;
    // Trapped at once, before Al comes: its cell, the boulder's and the rubble's turn to gems, not the walls'.
    CHECK(state.creatures[0].kind == Creature::Kind::kNone && state.score == 100);
    for (const int cell : {19, 35, 51})
        CHECK(state.cell(cell) == thing::kGem);
    CHECK(state.gemCount == 3 && state.cell(34) == 1);
}

void testSpiderKills() {
    Played room(kQuietRoom, {"S.A"});
    State &state = room.state;
    CHECK(room.go(".") == Outcome::kDied);
    CHECK(state.dead && room.told() == "dies0");
    // It has gone on already, and does while he's dead.
    CHECK(state.creatures[0].cell == 18 && state.creatures[0].halfWay);
    room.rules().deadHalf();
    CHECK(!state.creatures[0].halfWay);
    CHECK(room.rules().startAgain());
    CHECK(state.lives == 3 && !state.dead && state.al == 20 && state.cell(20) == thing::kAl);
    state.lives = 0;
    CHECK(!room.rules().startAgain());

    Played spared(kQuietRoom, {"S.A"});
    spared.rules().enterCode(642);
    CHECK(spared.go("....") == Outcome::kGoesOn);
    spared.rules().enterCode(643);
    CHECK(spared.go("....") == Outcome::kDied);
}

void testSnake() {
    Played room(kQuietRoom, {"Z..", "..A"});
    CHECK(room.go(".") == Outcome::kGoesOn);
    CHECK(room.go("U") == Outcome::kDied && room.told() == "off36 dies1");
    Played blocked(kQuietRoom, {"ZO.", "..A"});
    CHECK(blocked.go("U.") == Outcome::kGoesOn);
}

void testSpear() {
    // It rises a cell each half, and takes Al up as far as there's floor.
    Played room(kQuietRoom, {".", ".", ".A", ".", "^"});
    CHECK(room.go("L") == Outcome::kDied);
    CHECK(room.state.al == 18 && room.told() == "off51 dies2");
    CHECK(room.state.cell(18) == thing::kSpikes && room.state.cell(34) == thing::kSpearShaft);
    // Once risen it goes on to the top, whether he's still there or not.
    Played gone(kQuietRoom, {".A", "..", "..", "..", "^."});
    CHECK(gone.go("LR.") == Outcome::kGoesOn);
    CHECK(gone.state.cell(18) == thing::kSpikes && gone.state.cell(82) == thing::kSpearShaft);
    CHECK(!gone.state.creatures[0].spearRising);
    // Not past anything in the way.
    Played shielded(kQuietRoom, {".A", ".#", "O#", "^#"});
    CHECK(shielded.go("L..") == Outcome::kGoesOn && shielded.state.cell(66) == thing::kSpikes);
}

void testScore() {
    Played room(kQuietRoom, {"Agggg"});
    State &state = room.state;
    state.score = 4990;
    room.go("R");
    CHECK(state.score == 5040 && state.lives == 5);
    state.score = 9990;
    room.go("R");
    CHECK(state.score == 10040 && state.lives == 5);
    state.score = 14990;
    state.lives = 99;
    room.go("R");
    CHECK(state.lives == 99 && room.told() == "gem life off18 gem off19 gem life off20");
    state.score = 999960;
    room.go("R");
    CHECK(state.score == 0);
    state.bonus = 0;
    room.go("...");
    CHECK(state.bonus == 0);
}

void testPads() {
    Played room(8, {"A.p", "p.."});
    const State &state = room.state;
    room.go("RR");
    CHECK(state.al == 34 && state.moved && room.told() == "off18 off19 pad20");
    room.go(".");
    CHECK(state.al == 34);
    room.go("RL");
    CHECK(state.al == 20 && room.told() == "off34 off35 pad34");
    Played alone(8, {"Ap"});
    alone.go("R");
    CHECK(alone.state.al == 19);
}

void testInscriptions() {
    Played first(1, {"", "", "", "", "", "", "..A."});
    first.go("R");
    CHECK(first.told() == "off116 inscription96 points500" && first.state.score == 500);
    first.go("..");
    CHECK(first.told() == "message62");
    // Room 8's turn to wall, with Al put beside them.
    Played eighth(8, {"", "", "", "", "", "", "..A.."});
    eighth.go("R.");
    CHECK(eighth.told() == "off116 inscription109 points500");
    CHECK(eighth.state.al == 118 && eighth.state.cell(117) == thing::kLastWall);
    Played eleventh(11, {"A"});
    eleventh.state.al = 110;
    eleventh.go(".");
    CHECK(eleventh.state.lives == 5);
    Played fifteenth(15, {"A"});
    fifteenth.state.al = 49;
    fifteenth.go(".");
    CHECK(fifteenth.state.lives == 7);
}

void testHints() {
    const auto hints = [](int number, std::string_view steps) {
        Played room(number, {"A.............", "."});
        room.go(steps);
        return room.told();
    };
    CHECK(hints(4, "..") == "text" + std::to_string(int(ProgramText::kTrapSpiders)));
    CHECK(hints(5, "..") == "text" + std::to_string(int(ProgramText::kUseBoulders)));
    CHECK(hints(7, "..") == "message65 message68");
    CHECK(hints(11, "...") == "message71 message74 message77");
    CHECK(hints(17, ".") == "message83");
    CHECK(hints(19, "..") == "message89");
    Played shut(11, {"A............O"});
    shut.go("..");
    CHECK(shut.told() == "message71 message79");

    // The second hint of room 19 comes only when the step into its cell begins in a pass's second half.
    for (const bool second : {false, true}) {
        Played room(19, {"", "", "", "", "....."});
        room.state.al = 85;
        room.go(".");
        room.rules().beginPass();
        room.rules().firstHalf(second ? 0 : kStepRight);
        room.rules().secondHalf(second ? kStepRight : 0);
        room.rules().endPass();
        CHECK(room.state.al == 86 && room.told() == (second ? "message89 off85 message91" : "message89 off85"));
    }
}

void testWig() {
    Played room(14, {".........A.."});
    const State &state = room.state;
    room.go("R");
    CHECK(room.told() == "off27 inscription123 points500" && state.hair == Hair::kWig);
    room.go(".");
    CHECK(room.told() == "message80");
    room.go("R");
    CHECK(room.told() == "off28 wig28 middle82" && state.hair == Hair::kBald && state.cell(28) == thing::kWig);
    room.go("L");
    CHECK(state.hair == Hair::kWig && state.al == 28 && state.score == 500 + 500);

    // One step in 75 it falls off, to lie there even when the room starts again.
    Played later(kQuietRoom, {"A......"});
    later.state.hair = Hair::kWig;
    int steps = 0;
    while (later.state.hair == Hair::kWig && ++steps < 2000)
        later.go(steps % 2 ? "R" : "L");
    const int wig = later.state.wigCell;
    CHECK(steps < 2000 && wig == 18 && later.state.cell(wig) == thing::kWig);
    later.rules().startAgain();
    CHECK(later.state.wigCell == wig && later.state.hair == Hair::kBald);
}

void testPipe() {
    Played room(15, {"A"});
    room.go(".");
    CHECK(room.told().empty());
    room.state.setCell(156, thing::kGem);
    room.state.setCell(150, thing::kFirstWater);
    room.go("..");
    CHECK(room.told() == "pipe" && room.state.cell(155) == thing::kBrokenPipe);
    CHECK(room.state.cell(150) == thing::kFloor && room.state.cell(99) == thing::kFloor && room.state.cell(83) == 35);
}

void testWalls() {
    Played room(16, {"A"});
    room.state.setCell(66, thing::kBoulder);
    room.state.setCell(67, 3);
    CHECK(room.go(".") == Outcome::kGoesOn && room.told() == "walls");
    CHECK(room.state.cell(67) == thing::kFloor && room.state.cell(69) == 1 && room.state.cell(26) == thing::kFloor);

    // Al is drawn whole before the wall goes over him, and not again.
    Played crushed(16, {"", "", "", "######.", "######A"});
    crushed.rules().beginPass();
    crushed.rules().firstHalf(kStepUp);
    CHECK(crushed.rules().endPass() == Outcome::kDied);
    CHECK(crushed.told() == "off88 crushes dies3" && crushed.state.dead);
}

void testLight() {
    Played room(17, {"A"});
    CHECK(room.state.dark);
    room.go("..");
    CHECK(room.state.dark && room.told() == "message83");
    room.state.setCell(162, thing::kFloor);
    room.go(".");
    CHECK(!room.state.dark && room.told() == "message86" && room.state.cell(18) == thing::kAlLit);
}

void testCodes() {
    Played room(kQuietRoom, {"Agg"});
    const State &state = room.state;
    CHECK(room.rules().enterCode(325) == Outcome::kGoesOn && state.lives == 99);
    room.rules().enterCode(822);
    room.go("R");
    CHECK(state.score == 100);
    room.rules().enterCode(723);
    room.go("R");
    CHECK(state.score == 150);
    CHECK(room.rules().enterCode(123) == Outcome::kGoesOn && room.rules().enterCode(700) == Outcome::kGoesOn);
    CHECK(room.rules().enterCode(721) == Outcome::kGoesOn && state.roomNumber == kQuietRoom);
    CHECK(room.rules().enterCode(704) == Outcome::kRoomStarts && state.roomNumber == 4 && state.al == 19);
    CHECK(room.rules().enterCode(589) == Outcome::kWon);
}

} // namespace

static const reluva::test::Suite
    kSuite("paganitzu.unit.part1_rules",
           {
               {"a room's start", [](const std::filesystem::path &) { testStart(); }},
               {"steps", [](const std::filesystem::path &) { testSteps(); }},
               {"keys, gems and walls", [](const std::filesystem::path &) { testThings(); }},
               {"the door", [](const std::filesystem::path &) { testDoor(); }},
               {"the last room", [](const std::filesystem::path &) { testLastRoom(); }},
               {"boulders", [](const std::filesystem::path &) { testBoulders(); }},
               {"boulders at the edge", [](const std::filesystem::path &) { testBouldersAtTheEdge(); }},
               {"a spider", [](const std::filesystem::path &) { testSpider(); }},
               {"a trapped spider", [](const std::filesystem::path &) { testTrappedSpider(); }},
               {"a spider's kill", [](const std::filesystem::path &) { testSpiderKills(); }},
               {"a snake", [](const std::filesystem::path &) { testSnake(); }},
               {"a spear", [](const std::filesystem::path &) { testSpear(); }},
               {"score and lives", [](const std::filesystem::path &) { testScore(); }},
               {"pads", [](const std::filesystem::path &) { testPads(); }},
               {"inscriptions", [](const std::filesystem::path &) { testInscriptions(); }},
               {"hints", [](const std::filesystem::path &) { testHints(); }},
               {"the wig", [](const std::filesystem::path &) { testWig(); }},
               {"the pipe", [](const std::filesystem::path &) { testPipe(); }},
               {"sliding walls", [](const std::filesystem::path &) { testWalls(); }},
               {"the light", [](const std::filesystem::path &) { testLight(); }},
               {"codes", [](const std::filesystem::path &) { testCodes(); }},
           });
