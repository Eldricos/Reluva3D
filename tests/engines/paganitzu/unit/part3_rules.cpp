// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: Part 3's rules, on made-up rooms, and its saved games.

#include "common/bytes.h"
#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/formats/saves.h"
#include "engines/paganitzu/part3/rules.h"
#include "engines/paganitzu/part3/show.h"
#include "engines/paganitzu/part3/state.h"

#include "tests/engines/paganitzu/files.h"
#include "tests/support/test.h"

#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::paganitzu;
using namespace reluva::paganitzu::part3;

namespace {

namespace thing = part3::thing;

constexpr int kQuietRoom = 3; // where nothing happens by itself
constexpr size_t kWords = 1487;
constexpr size_t kHeader = 7;

/** Writes down what it's told, in short words. */
class Log : public Show {
public:
    std::string text;

    using Show::message;
    void alSetsOff(int from) override { add("off", from); }
    void boulderMoves(int /*from*/, int to) override { add("boulder", to); }
    void doorOpens() override { add("opens"); }
    void pointsWon(int points) override { add("points", points); }
    void lifeWon() override { add("life"); }
    void message(ProgramText which) override {
        add(which == ProgramText::kDoorShut ? "shut" : which == ProgramText::kSleeper ? "sleeps" : "says");
    }
    void message(int number) override { add("message", number); }
    void ballTaken(int cell) override { add("ball", cell); }
    void oozeGoes(int cell) override { add("ooze", cell); }
    void oneWayTurns(int cell) override { add("turns", cell); }
    void oneWayShows(const OneWay &passage) override { add("shows", passage.cell); }
    void statueMoves(int /*from*/, int to) override { add("statue", to); }
    void statuesBreak(std::span<const int> cells) override { add("break", int(cells.size())); }
    void curseTurns() override { add("curse"); }
    void alJumps(int /*from*/) override { add("jumps"); }
    void alShoved(int from) override { add("shoved", from); }
    void worldTurns() override { add("world"); }
    void worldWon() override { add("won"); }
    void shooterFires(int cell) override { add("fires", cell); }
    void alDies() override { add("dies"); }
    void wallsVanish(std::span<const int> cells) override { add("vanish", int(cells.size())); }
    void oozeDrains() override { add("drains"); }
    void doorHops(int from) override { add("hops", from); }
    void blocksMove(int step) override { add("blocks", step); }

private:
    void add(const std::string &word) { text += (text.empty() ? "" : " ") + word; }
    void add(const std::string &word, int number) { add(word + std::to_string(number)); }
};

using Rows = std::initializer_list<std::string_view>;

/** A room just started, with another after it, and Al led through it. */
class Played {
public:
    /** @param others Rooms besides, by their numbers. */
    Played(int number, Rows rows, std::initializer_list<std::pair<size_t, Rows>> others = {})
        : _rules(state, _rooms, log, 1) {
        constexpr size_t kRooms = 30;
        std::vector<Room> rooms(kRooms);
        rooms.at(size_t(number)) = test::makeRoom(rows, test::kThings3);
        if (number < kLastRoom)
            rooms.at(size_t(number) + 1) = test::makeRoom({".A"}, test::kThings3);
        for (const auto &[other, itsRows] : others)
            rooms.at(other) = test::makeRoom(itsRows, test::kThings3);
        CHECK(!_rooms.read(test::makeBsave(test::makeRooms(rooms))));
        state.roomNumber = number;
        _rules.startRoom();
        told();
    }

    State state;
    Log log;

    Rules &rules() { return _rules; }

    /** Plays a pass for each letter, a step (U, D, L or R) or none (.). */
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
    const Played game(kQuietRoom, {"A.gO~RBPQeE^", "udlrD:w"});
    const State &state = game.state;
    CHECK(state.al == 18 && state.exit == 38 && state.keys == 1 && state.gemCount == 1 && state.flowCount == 1);
    CHECK(state.bonus == 500 && state.lives == 5 && state.world == World::kOrdinary && state.curse == Curse::kNone);
    CHECK(state.statueCount == 9 && state.oneWayCount == 4 && state.oneWays[1].what() == 36);
    CHECK(state.creatureCount == 2 && state.creatures[1].kind == Creature::Kind::kShooter);
    CHECK(state.creatures[0].kind == Creature::Kind::kWorm && state.creatures[0].way == kStepRight);
    // Runners leave the cells they start in.
    CHECK(state.cell(40) == thing::kFloor);
}

void testRedBall() {
    Played game(kQuietRoom, {"RA~.", "P"});
    game.go("R");
    CHECK(game.state.al == 19 && game.told().empty()); // ooze is a wall without one
    game.go("L");
    CHECK(game.state.hasRedBall && game.state.cell(18) == thing::kFixedEmpty && game.told() == "ball18");
    game.go("R");
    CHECK(!game.state.hasRedBall && game.state.al == 19 && game.told() == "ooze20");
    game.go("RR");
    CHECK(game.state.al == 21);
}

void testOneWays() {
    // Its way let go, Al is in it, and it's there again behind him.
    Played game(kQuietRoom, {"Ar.B"});
    game.go("RR");
    CHECK(game.state.al == 20 && game.told() == "off18 off19 shows19" && game.state.cell(19) == 37);
    game.go("L");
    CHECK(game.state.al == 20);
    // A blue ball turns it round.
    game.go("RL");
    CHECK(game.state.oneWays[0].way == 3 && game.state.cell(19) == 36 && !game.state.hasBlueBall);
    CHECK(game.told() == "ball21 turns19 shows19");
    game.go("L");
    CHECK(game.state.al == 19);

    Played boulders(kQuietRoom, {"AOr.", "", "", "Ol."});
    boulders.go("R");
    CHECK(boulders.state.cell(20) == thing::kBoulder);
    boulders.go("RR");
    CHECK(boulders.state.al == 20 && boulders.state.cell(21) == thing::kBoulder);
}

void testStatues() {
    Played game(kQuietRoom, {"AP..#"});
    game.go("RRRR");
    CHECK(game.told() == "ball19 statue20 off18 statue21 off19" && game.state.al == 20);
    CHECK(game.state.cell(21) == thing::kLooseEmpty);

    // Beside another it's gone, and that one too, though it's the way out.
    Played broken(kQuietRoom, {"AP.D", "g"});
    broken.go("RR");
    CHECK(broken.heard("break2") && broken.state.cell(20) == thing::kFloor && broken.state.cell(21) == thing::kFloor);
    broken.go("LD");
    CHECK(broken.state.keys == 0 && !broken.heard("opens") && broken.state.cell(21) == thing::kFloor);
}

void testWayOut() {
    Played game(kQuietRoom, {"AD", "g"});
    game.go("R");
    CHECK(game.state.al == 18 && game.told() == "shut");
    CHECK(game.go("DUR") == Outcome::kRoomStarts);
    CHECK(game.state.roomNumber == kQuietRoom + 1 && game.state.al == 19);
    CHECK(game.state.score == 1529 && game.heard("points1499"));

    // Its pictures, as it opens and then in turn.
    Played open(kQuietRoom, {"Ag#D"});
    open.go("R");
    int last = open.state.cell(21);
    CHECK(thing::isOpenDoor(last));
    for (int i = 0; i < 20; ++i) {
        open.go(".");
        const int now = open.state.cell(21);
        CHECK(now > last || now >= thing::kOpenDoorA);
        last = now;
    }
}

void testWorms() {
    Played game(kQuietRoom, {"w..", ".#.", "...", "", "", "A"});
    const Creature &worm = game.state.creatures[0];
    game.go("..");
    CHECK(worm.cell == 20 && game.state.cell(20) == thing::kTail && game.state.cell(19) == thing::kTailEnd);
    CHECK(game.state.cell(18) == thing::kFloor);
    game.go("..");
    CHECK(worm.cell == 52);

    // In a dead end it's stuck till a way opens, and its tail isn't one.
    Played stuck(kQuietRoom, {"w..#", "", "", "", "", "A"});
    stuck.go("....");
    CHECK(stuck.state.creatures[0].kind == Creature::Kind::kStuckWorm && stuck.state.creatures[0].cell == 20);
    stuck.state.setCell(21, thing::kFloor);
    stuck.go(".");
    CHECK(stuck.state.creatures[0].kind == Creature::Kind::kWorm && stuck.state.creatures[0].cell == 21);

    // It pushes Al along, as far as he can go.
    Played shoved(kQuietRoom, {"w..A..."});
    shoved.go("..........");
    CHECK(shoved.state.al == 24 && !shoved.state.dead && shoved.heard("shoved21 shoved22 shoved23"));
}

void testShooters() {
    // They hit across ooze, and not through a wall.
    Played game(kQuietRoom, {"A.~^"});
    CHECK(game.go(".") == Outcome::kDied && game.state.dead && game.told() == "fires21 dies");
    CHECK(game.rules().playsOnDead());
    game.go("RR");
    CHECK(game.state.al == 18 && game.state.dead);
    CHECK(game.rules().startAgain() && !game.state.dead && game.state.lives == 4);

    Played hidden(kQuietRoom, {"A.O.^"});
    hidden.go("...");
    CHECK(!hidden.state.dead);

    Played unkillable(kQuietRoom, {"A.^"});
    unkillable.rules().enterCode(642);
    unkillable.go("R");
    CHECK(!unkillable.state.dead && unkillable.state.al == 19);
}

void testCodes() {
    Played game(kQuietRoom, {"Agg"});
    Rules &rules = game.rules();
    CHECK(rules.enterCode(822) == Outcome::kGoesOn);
    game.go("R");
    CHECK(game.state.score == 60);
    CHECK(rules.enterCode(823) == Outcome::kGoesOn);
    CHECK(rules.enterCode(325) == Outcome::kGoesOn && game.state.lives == 99);
    CHECK(rules.enterCode(589) == Outcome::kWon);
    // The program's own numbers, 100 higher than what's typed.
    for (const int code : {425, 689, 721, 801})
        CHECK(rules.enterCode(code) == Outcome::kGoesOn && game.state.roomNumber == kQuietRoom);
}

void testCurse() {
    Played game(14, {"AE", "..............", ".............."});
    game.go("RR");
    CHECK(game.told() == "sleeps sleeps" && game.state.curse == Curse::kNone);
    game.go("R");
    CHECK(game.state.isDevil() && game.told() == "says says says says says curse");
    const int from = game.state.al;
    game.go("D");
    CHECK(game.state.al != from && game.heard("jumps") && game.state.isDevil());
    game.go(std::string(50, '.'));
    CHECK(game.state.curse == Curse::kWaiting && game.told() == "curse");
    // Then by chance, about once in 130 passes.
    int strikes = 0;
    for (int i = 0; i < 2000; ++i) {
        game.go(".");
        strikes += game.told() == "curse";
    }
    CHECK(strikes > 10 && strikes < 40);
}

void testOtherWorld() {
    constexpr int kEntrance = 81;
    constexpr size_t kItsCells = 27;
    const auto enter = [](Played &game) {
        game.state.setCell(kEntrance, thing::kFloor);
        CHECK(game.go("L") == Outcome::kRoomStarts && game.state.world == World::kOther &&
              game.told() == "off82 world");
    };
    const Rows room{"g", "", "", "", "A."};

    Played won(13, room, {{kItsCells, {"gA"}}});
    enter(won);
    CHECK(won.state.al == 19 && won.state.keys == 1 && won.state.roomNumber == 13);
    CHECK(won.go("L") == Outcome::kRoomStarts && won.state.roomNumber == 14 && won.state.world == World::kOrdinary);
    CHECK(won.state.lives == 9 && won.told() == "off19 won life life life points5500 life world");

    // A devil that comes to Al sends him back, as giving up does, and neither costs a life.
    Played caught(13, room, {{kItsCells, {"w...A"}}});
    enter(caught);
    CHECK(caught.state.creatures[0].kind == Creature::Kind::kDevil);
    CHECK(caught.go("....") == Outcome::kRoomStarts);
    CHECK(caught.state.world == World::kOrdinary && caught.state.roomNumber == 13 && caught.state.al == 82);
    caught.told();
    enter(caught);
    CHECK(caught.rules().startAgain() && caught.state.world == World::kOrdinary && caught.state.lives == 5);
}

void testTalk() {
    Played game(1, {"A"});
    game.go("...");
    CHECK(game.told() == "message251" && game.state.event == 1);

    Played red(6, {"RA"});
    red.go(".L.");
    CHECK(red.told() == "ball18 message305");
}

void testRoom13() {
    Played game(13, {"", "", "", "", "", "", "", "", "", "..A."});
    CHECK(game.state.al == 164);
    game.go(".R");
    CHECK(game.told() == "off164");
    game.go("L.");
    CHECK(game.heard("vanish3") && game.state.cell(81) == thing::kFloor && game.state.cell(83) == thing::kFloor);
}

void testRoom14() {
    constexpr int kGap = 61;
    Played game(14, {"A"});
    game.state.event = 1;
    game.go(".");
    CHECK(game.told().empty());
    game.state.setCell(kGap, thing::kLooseEmpty);
    game.go(".");
    CHECK(game.told() == "drains" && game.state.cell(5) == thing::kBlock && game.state.cell(44) == thing::kFloor);
}

void testRoom15() {
    Played game(15, {"Ag#D", ".............."});
    game.go("R");
    CHECK(game.heard("hops21") && game.state.exit != 21 && thing::isOpenDoor(game.state.cell(game.state.exit)));
    CHECK(game.state.cell(21) == thing::kFloor);
    game.go(std::string(13, '.'));
    CHECK(game.told().empty());
    game.go("..");
    CHECK(game.heard("hops"));
}

void testRoom20() {
    constexpr size_t kSecondHalf = 29;
    constexpr size_t kItsWorld = 26;
    const std::string_view floor = "..............";
    Played game(20, {floor, floor, floor, floor, floor, floor, floor, floor, "Dg............", "..A..........."},
                {{kSecondHalf, {"", "", "", "", "", "", "", "......A.......", "D"}}, {kItsWorld, {"gA"}}});
    game.go(std::string(14, '.'));
    CHECK(game.told() == "blocks0 blocks1 blocks2");
    int blocks = 0;
    for (int cell = 1; cell <= kCells; ++cell)
        blocks += game.state.cell(cell) == thing::kBlock;
    CHECK(blocks == 8);
    // The first half's way out only shows where the second is.
    game.state.event = 0;
    game.state.al = 163;
    game.state.setCell(game.state.exit, thing::kFirstOpenDoor);
    CHECK(game.go(".") == Outcome::kRoomStarts && game.heard("message319"));
    CHECK(game.state.al == 136 && game.state.roomNumber == 20 && game.state.event == 1);
    CHECK(game.go(".") == Outcome::kRoomStarts && game.state.world == World::kOther && game.heard("message321"));
    CHECK(game.go("L") == Outcome::kWon && game.heard("points25500"));
}

/** What's put somewhere by chance stays where it is if there's nowhere else. */
void testNoPlaceLeft() {
    const auto fill = [](Played &game) {
        for (int cell = 1; cell <= kCells; ++cell)
            if (cell != game.state.al && cell != game.state.exit)
                game.state.setCell(cell, thing::kBlock);
    };
    Played door(15, {"Ag#D"});
    door.go("R");
    const int exit = door.state.exit;
    fill(door);
    door.go(std::string(15, '.'));
    CHECK(door.state.exit == exit && thing::isOpenDoor(door.state.cell(exit)));

    Played blocks(20, {"D", "", "A"});
    fill(blocks);
    blocks.go(std::string(14, '.'));
    CHECK(blocks.heard("blocks2"));

    Played devil(kQuietRoom, {"A"});
    fill(devil);
    devil.state.setCell(devil.state.al, thing::kAl);
    devil.state.curse = Curse::kStruck;
    devil.go("R");
    CHECK(devil.heard("jumps") && devil.state.al == 18);
}

/** A game some way into a room, with some of everything. */
void playMidway(Played &game) {
    game.go("RRL.");
    game.state.score = 654321;
    game.state.lives = 23;
}

constexpr Rows kMidway{"Agg.~Ol.", "w...#D#^", "", "RBPQ:eud"};

void testSaving() {
    Played game(kQuietRoom, kMidway);
    playMidway(game);
    const std::vector<uint8_t> file = game.state.save();
    CHECK(file.size() == kHeader + kWords * 2);
    const auto word = [&](size_t at) { return readLE16(&file[kHeader + at * 2]); };
    CHECK(word(1) == game.state.al && word(3) == kQuietRoom && word(1486) == game.state.passes);
    CHECK(word(726) == game.state.statueCount && word(727) == game.state.oneWayCount && word(728) == game.state.bonus);
    SavedGame seen;
    CHECK(!readSavedGame(file, 3, seen));
    CHECK(seen.roomNumber == kQuietRoom && seen.player == game.state.al - 1 && seen.score == 654321);

    State read;
    CHECK(!read.load(file) && read.save() == file);
    CHECK(read.lives == 23 && read.creatureCount == 2 && read.oneWayCount == 3 &&
          read.oneWays[0].cell == game.state.oneWays[0].cell);
    CHECK(read.creatures[0].was == game.state.creatures[0].was &&
          read.creatures[0].tail == game.state.creatures[0].tail);
    CHECK(read.load(std::span(file).first(file.size() - 2)) && read.score == 654321);
}

// Whatever a word of the file holds, it's refused, or the game plays on.
void testDamaged() {
    Played game(kQuietRoom, kMidway);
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
    kSuite("paganitzu.unit.part3_rules",
           {
               {"a room's start", [](const std::filesystem::path &) { testStart(); }},
               {"a red ball", [](const std::filesystem::path &) { testRedBall(); }},
               {"one-way passages", [](const std::filesystem::path &) { testOneWays(); }},
               {"statues", [](const std::filesystem::path &) { testStatues(); }},
               {"the way out", [](const std::filesystem::path &) { testWayOut(); }},
               {"worms", [](const std::filesystem::path &) { testWorms(); }},
               {"shooters", [](const std::filesystem::path &) { testShooters(); }},
               {"codes", [](const std::filesystem::path &) { testCodes(); }},
               {"the curse", [](const std::filesystem::path &) { testCurse(); }},
               {"the other world", [](const std::filesystem::path &) { testOtherWorld(); }},
               {"what's said", [](const std::filesystem::path &) { testTalk(); }},
               {"room 13", [](const std::filesystem::path &) { testRoom13(); }},
               {"room 14", [](const std::filesystem::path &) { testRoom14(); }},
               {"room 15", [](const std::filesystem::path &) { testRoom15(); }},
               {"room 20", [](const std::filesystem::path &) { testRoom20(); }},
               {"no place left", [](const std::filesystem::path &) { testNoPlaceLeft(); }},
               {"saving", [](const std::filesystem::path &) { testSaving(); }},
               {"damaged saved games", [](const std::filesystem::path &) { testDamaged(); }},
           });
