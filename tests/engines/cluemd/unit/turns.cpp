// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's turns on the screen: moving, suggesting,
// snooping, accusing and the notes, on the made-up install's board
// (install.h's cluemdWays), with a deal known from match.cpp.

#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/ui/desk.h"
#include "engines/cluemd/ui/match_screen.h"
#include "tests/engines/cluemd/install.h"
#include "tests/engines/cluemd/pressing.h"
#include "tests/engines/cluemd/rig.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace reluva;
using namespace reluva::cluemd;
using test::click;
using test::pause;
using test::press;
using test::release;
using test::shows;
using test::tap;

namespace {

// Three play; `others` say what the second and the third are.
Players three(PlayerKind others = PlayerKind::kHuman) {
    Players players;
    players[0].kind = PlayerKind::kHuman;
    players[1].kind = others;
    players[1].name = "Bo";
    players[2].kind = others;
    return players;
}

// Three people's game, the first to play about to throw a 5 and a 3. Their
// cards are 21 26 6 25 9 13 10 17 14, 1 5 2 3 15 19 29 8 18 and 20 7 27 12
// 30 24 22 4 28.
struct Table : test::Rig {
    explicit Table(const std::filesystem::path &tmp, PlayerKind others = PlayerKind::kHuman,
                   Display display = Display::kEga, const std::map<std::string, std::string> &settings = {})
        : Rig(tmp, settings, display), desk(stage, data, tmp / "saves"),
          match(data.program.board, three(others), chance) {}

    Outcome play(const std::vector<test::Step> &steps) {
        system.steps.insert(system.steps.end(), steps.begin(), steps.end());
        const Outcome outcome = MatchScreen(desk, match, chance, Levels::kOne).run();
        CHECK(system.done());
        return outcome;
    }
    // Checks the card at a pixel; 0 is a card's back.
    test::Step card(int x, int y, uint8_t number) const {
        return {[this, x, y, number](const Surface &shown) {
            const Surface &card = data.pictures.cards[number];
            bool same = true;
            for (int row = 0; row < card.h; ++row)
                same = same && std::equal(card.row(row), card.row(row) + card.w, shown.row(y + row) + x);
            CHECK(same);
        }};
    }
    int seen() const { return int(std::ranges::count(match.seats[0].notes, kSeenMark)); }

    Chance chance{Chance::Kind::kOriginal, 7};
    Desk desk;
    Match match;
};

// A small picture of the board's, by install.h's colours, at a pixel.
test::Step piece(int x, int y, int number) {
    return {[=](const Surface &shown) { CHECK(shown.row(y)[x] == test::cluemdPieceColour(number)); }};
}
test::Step dice(int first, int second) {
    return {[=](const Surface &shown) {
        CHECK(shown.row(31)[272] == test::cluemdPieceColour(kDiceNumber + first));
        CHECK(shown.row(40)[288] == test::cluemdPieceColour(kDiceNumber + second));
    }};
}

// The middle of a place's cell: a square's, or its area's.
test::Step square(int place) {
    return click(place % Board::kColumns * 8 + 4, place / Board::kColumns * 8 + 4);
}
test::Step area(int place) {
    return click((place - Board::kFirstRoom) * 8 + 4, 84);
}
const test::Step kDone = area(Board::kDonePanel);
const test::Step kSuggest = area(Board::kSuggestPanel);

// A card of the screens of ten and of twelve, from 0.
test::Step ofTen(int i) {
    return click(20 + i % 5 * 64, 20 + i / 5 * 96);
}
test::Step ofTwelve(int i) {
    return click(20 + i % 6 * 48, 30 + i / 6 * 96);
}
const test::Step kExitTen = click(130, 90);
const test::Step kExitThree = click(114, 106);

// An item of the Play menu, from 1.
std::vector<Event> choose(int item) {
    return {press(230, 3), release(230, 3), press(230, (item + 1) * 8 + 4), release(230, (item + 1) * 8 + 4)};
}

void testMoving(const std::filesystem::path &tmp) {
    Table table(tmp);
    const Outcome outcome =
        table.play({shows("suspect 0"), shows("goes first."), tap(key::kReturn), pause(5), dice(5, 3),
                    // Nothing there; too far away; then a step, back, and on again.
                    click(200, 150), square(121), pause(2), dice(5, 3), square(120), dice(4, 3), square(120),
                    dice(4, 4), square(120), square(121), dice(2, 4), kDone, pause(2), dice(2, 4),
                    // Into the room, where only suggesting and being done do anything.
                    square(122), area(175), kDone, pause(4), dice(0, 4), piece(256, 152, kSuggestPanel), square(122),
                    pause(2), kDone, square(126), square(127), square(128), square(129), kDone, pause(3),
                    // Nothing is left to move by.
                    piece(256, 24, kDicePanel), piece(264, 28, kTurnDone), square(130), kDone, shows("suspect 1 (Bo)"),
                    shows("goes on."), tap(key::kReturn), pause(5), test::leave()});
    CHECK(outcome == Outcome::kLeave);
    CHECK(table.match.seats[0].place == 129 && table.match.current == 1 && table.match.history.empty());
}

// On CGA the numbers are elsewhere in the panel, and the dice narrower.
void testCgaDice(const std::filesystem::path &tmp) {
    Table table(tmp, PlayerKind::kHuman, Display::kCga);
    const auto at = [](int x, int y, int number) {
        return test::Step(
            [=](const Surface &shown) { CHECK(shown.row(y)[x] == test::cluemdPieceColour(number, true)); });
    };
    table.play({tap(key::kReturn), pause(5), at(275, 30, kRollingDice + 4), at(276, 30, kDiceNumber + 5),
                at(291, 39, kDiceNumber + 5), at(276, 40, kRollingDice + 4), at(292, 40, kDiceNumber + 3),
                at(271, 40, kDicePanel), at(272, 40, kRollingDice + 4), at(311, 54, kRollingDice + 4),
                at(312, 54, kDicePanel), test::leave()});
}

// The bell, for what can't be chosen, while Sounds is ticked.
void testBell(const std::filesystem::path &tmp) {
    Table table(tmp);
    const auto rings = [&](bool wanted) {
        return test::Step([&table, wanted](const Surface &) {
            const std::vector<int16_t> heard = table.system.hear(1000);
            int waves = 0;
            for (size_t i = 1; i < heard.size(); ++i)
                waves += heard[i - 1] <= 0 && heard[i] > 0;
            std::printf("%zu %d %d\n", heard.size(), waves, heard.empty() ? 0 : heard[100]);
            CHECK(!heard.empty() && (wanted ? waves > 440 && waves < 456 : waves == 0)); // half a second of 896 Hz
        });
    };
    const auto tick = [&](bool sounds) {
        return test::Step(
            [&table, sounds](const Surface &) { table.desk.menus().setTicked(Command::kSounds, sounds); });
    };
    table.play({tap(key::kReturn), pause(5), square(120), rings(false), square(130), rings(true), pause(1),
                rings(false), tick(false), square(130), rings(false), pause(1), tick(true), square(130), rings(true),
                test::leave()});

    test::Rig quiet(tmp, {{"master_volume", "0"}});
    quiet.stage.ring();
    CHECK(std::ranges::count(quiet.system.hear(100), 0) == 2205);
}

void testSuggesting(const std::filesystem::path &tmp) {
    Table table(tmp);
    table.match.seats[0].place = 122;
    const Outcome outcome =
        table.play({tap(key::kReturn), pause(5), area(175), kDone, pause(4), kSuggest, shows("prompt 2"), click(10, 80),
                    ofTen(6), shows("prompt 3"), ofTen(1),
                    // The first of each one's cards that will do, while the button is held.
                    shows("suspect 1"), shows("(Bo)"), shows("suspect 2"), table.card(32, 16, 0),
                    test::Step(press(40, 20)), table.card(32, 16, 1), test::Step(release(40, 20)),
                    table.card(32, 16, 0), kExitThree, pause(1), piece(264, 28, kTurnDone), test::leave()});
    CHECK(outcome == Outcome::kLeave);
    const std::array<Seat, kSuspects> &seats = table.match.seats;
    CHECK(seats[0].notes[0] == kSeenMark && seats[0].notes[23] == kSeenMark && table.seen() == 2);
    CHECK(seats[6].place == 175 && seats[6].called);
    const Theory said = {1, 19, 24};
    CHECK(table.match.history.size() == 1 && table.match.history[0].theory == said &&
          table.match.history[0].answered[1] && !table.match.history[0].answered[3]);
}

void testReplyingByHand(const std::filesystem::path &tmp) {
    Table table(tmp);
    table.match.seats[0].place = 175;
    table.match.seats[0].called = true;
    table.match.seats[1].autoReply = false;
    const Outcome outcome = table.play(
        {// Called there, so they may suggest before moving; nobody has two of their own.
         tap(key::kReturn), pause(5), dice(5, 3), piece(256, 152, kSuggestPanel), kSuggest, ofTen(2), ofTen(2),
         shows("suspect 1 (Bo)"), shows("picks a card."), tap(key::kReturn), table.card(16, 16, 1),
         table.card(80, 16, 15), ofTen(1), shows("suspect 1"), test::Step(press(40, 20)), table.card(32, 16, 15),
         test::Step(release(40, 20)), kExitThree, kDone, shows("goes on."), tap(key::kReturn), pause(5),
         // Their own choice is in the menu's tick, for each player.
         test::Step([&](const Surface &) { CHECK(!table.desk.menus().ticked(Command::kAutoReply)); }),
         test::Step(choose(4)), test::leave()});
    CHECK(outcome == Outcome::kLeave && table.match.seats[1].autoReply && table.match.seats[0].autoReply);
    CHECK(table.match.seats[0].notes[14] == kSeenMark && table.match.seats[0].notes[0] == kNoMark);
    CHECK(!table.match.seats[0].called);
}

void testNobodyAnswers(const std::filesystem::path &tmp) {
    Table table(tmp);
    table.match.seats[0].place = 175;
    table.match.seats[0].called = true;
    table.match.seats[1].cards.erase(table.match.seats[1].cards.begin()); // the room
    CHECK(table.play({tap(key::kReturn), pause(5), kSuggest, ofTen(0), ofTen(2), shows("Not one"),
                      shows("of you knows."), tap(key::kReturn), piece(264, 28, kTurnDone), test::leave()}) ==
          Outcome::kLeave);
    CHECK(table.seen() == 0 && table.match.history.size() == 1);
}

void testSnooping(const std::filesystem::path &tmp) {
    Table table(tmp);
    table.match.seats[0].place = 122;
    uint8_t card = 0;
    const Outcome outcome = table.play(
        {tap(key::kReturn), pause(5), square(123), square(166), square(125), kDone, pause(1), shows("prompt 0"),
         shows("Bo"), ofTen(2), ofTen(1), shows("prompt 1"),
         // One card, as often as they like.
         test::Step(press(20 + 64, 20)), test::Step([&](const Surface &shown) {
             for (const uint8_t c : table.match.seats[2].cards)
                 if (std::equal(shown.row(16) + 80, shown.row(16) + 80 + kCardW, table.data.pictures.cards[c].row(0)))
                     card = c;
         }),
         test::Step(release(20 + 64, 20)), test::Step(press(20, 20)), table.card(16, 16, 0),
         test::Step(release(20, 20)), test::Step(press(20 + 64, 20)),
         test::Step([&](const Surface &shown) { table.card(80, 16, card).look(shown); }),
         test::Step(release(20 + 64, 20)), kExitTen,
         // Then on, the rest of the way still chosen.
         dice(2, 3), kDone, pause(1), dice(2, 3), test::leave()});
    CHECK(outcome == Outcome::kLeave && table.match.seats[0].place == 125);
    CHECK(card && table.seen() == 1 && table.match.seats[0].notes.at(size_t(card - 1)) == kSeenMark);

    // Not over someone's shoulder.
    Table shared(tmp);
    shared.match.seats[0].place = 123;
    shared.match.seats[2].place = 166;
    CHECK(shared.play({tap(key::kReturn), pause(5), square(166), square(125), kDone, pause(2), dice(3, 3), kDone,
                       pause(1), test::leave()}) == Outcome::kLeave);
    CHECK(shared.seen() == 0 && shared.match.seats[0].place == 125);
}

void testAccusing(const std::filesystem::path &tmp) {
    Table table(tmp);
    table.desk.menus().setTicked(Command::kFastGame, true);
    const std::vector<test::Step> all = {
        // Thought better of; then wrong, after which there's only being done.
        tap(key::kReturn), pause(3), test::Step(choose(1)), shows("Is it so ?"), tap(key::kEscape),
        test::Step(choose(1)), tap(key::kReturn), shows("prompt 5"), ofTen(3), shows("prompt 4"), ofTwelve(10),
        shows("prompt 6"), ofTen(1), shows("It is not."), tap(key::kReturn), piece(264, 28, kTurnDone),
        test::Step(choose(1)), piece(264, 28, kTurnDone), kDone, shows("suspect 1 (Bo)"), tap(key::kReturn), pause(3),
        // Right.
        test::Step(choose(1)), tap(key::kReturn), ofTen(3), ofTwelve(10), ofTen(0), pause(3), shows("Well done"),
        shows("suspect 1 (Bo)"), shows("It is indeed."), tap(key::kReturn), shows("On paper ?"), tap(key::kReturn),
        shows("printed/Game.txt"), tap(key::kReturn)};
    CHECK(table.play(all) == Outcome::kGoOn);
    CHECK(table.match.seats[0].out && !table.match.seats[1].out && table.match.history.size() == 2);
    CHECK(table.match.history.back().accusation && table.match.history.back().theory == table.match.solution());

    // Nobody left is the end of it too, whenever they accuse in their turn.
    Table wrong(tmp);
    wrong.desk.menus().setTicked(Command::kFastGame, true);
    std::vector<test::Step> steps;
    for (int i = 0; i < 3; ++i) {
        steps.insert(steps.end(), {tap(key::kReturn), pause(3)});
        if (i == 1) // from another screen
            steps.push_back(test::Step(choose(3)));
        steps.insert(steps.end(), {test::Step(choose(1)), tap(key::kReturn), ofTen(0), ofTwelve(0), ofTen(0),
                                   shows("It is not."), tap(key::kReturn), kDone});
    }
    CHECK(wrong.play(steps) == Outcome::kGoOn && wrong.match.over());
}

void testNotesAndCards(const std::filesystem::path &tmp) {
    Table table(tmp);
    const auto box = [](char mark) { return test::reads(35, 12, std::string("[") + mark + "]"); };
    const test::Step mark = click(290, 100);
    const Outcome outcome =
        table.play({tap(key::kReturn), pause(5),
                    // Room 0's box goes round; room 5's says it's theirs, and suspect 0 is on the left.
                    test::Step(choose(2)), test::reads(20, 12, "room 0........."), box(' '), mark, box('?'), mark,
                    box('X'), mark, box('Y'), mark, box(' '), mark, test::reads(20, 5, "room 5.........[C]"),
                    click(290, 44), test::reads(20, 5, "room 5.........[C]"), test::reads(1, 3, "suspect 0......[C]"),
                    test::reads(1, 19, "weapon 7.......[ ]"), click(200, 139), dice(5, 3),
                    // Their own cards, each looked at while the button is held.
                    test::Step(choose(3)), table.card(16, 16, 0), test::Step(press(20, 20)), table.card(16, 16, 21),
                    test::Step(release(20, 20)), table.card(16, 16, 0), kExitTen, dice(5, 3),
                    // A new game can be asked for from there.
                    test::Step(choose(3)), click(84, 3), click(84, 20), tap(key::kReturn)});
    CHECK(outcome == Outcome::kNewGame && table.match.seats[0].notes[0] == kUnsureMark);
}

// The same by keys of their own; and a card isn't left turned over by a window that loses the focus.
void testShortcuts(const std::filesystem::path &tmp) {
    Table table(tmp, PlayerKind::kHuman, Display::kEga,
                {{"binding.interface.show_notes", "key:N"},
                 {"binding.interface.show_cards", "key:C"},
                 {"binding.interface.accuse", "key:A"}});
    const Outcome outcome = table.play({pause(1),
                                        tap('n'),
                                        shows("goes first."),
                                        tap(key::kReturn),
                                        pause(5),
                                        tap('n'),
                                        test::reads(1, 3, "suspect 0......[C]"),
                                        tap('n'),
                                        tap('c'),
                                        table.card(16, 16, 0),
                                        test::Step(press(20, 20)),
                                        table.card(16, 16, 21),
                                        test::Step(test::focus(false)),
                                        test::Step(test::focus(true)),
                                        table.card(16, 16, 0),
                                        kExitTen,
                                        shows("suspect 0......[C]"),
                                        click(200, 139),
                                        dice(5, 3),
                                        tap('a'),
                                        shows("Is it so ?"),
                                        tap(key::kEscape),
                                        test::leave()});
    CHECK(outcome == Outcome::kLeave);
}

void testStoppingBehind(const std::filesystem::path &tmp) {
    // The first begins, with ones on both dice.
    uint32_t seed = 0;
    for (;; ++seed) {
        Chance chance(Chance::Kind::kOriginal, seed);
        if (chance.below(kSuspects) >= 2 && chance.dice().total() == 2)
            break;
    }
    for (const bool stops : {true, false}) {
        Table table(tmp);
        table.chance = Chance(Chance::Kind::kOriginal, seed);
        table.match.seats[0].place = 122;
        table.match.seats[1].place = 124;
        std::vector<test::Step> steps = {tap(key::kReturn),
                                         pause(5),
                                         square(123),
                                         kDone,
                                         pause(1),
                                         shows("suspect 0"),
                                         shows("Wait for suspect 1 there?")};
        if (stops)
            steps.insert(steps.end(), {tap(key::kReturn), piece(264, 28, kTurnDone)});
        else // they can't stop short, nor go where the other is
            steps.insert(steps.end(), {tap(key::kEscape), kDone, pause(2), square(124), pause(2), dice(0, 1),
                                       square(122), pause(2), square(166), dice(0, 0)});
        steps.push_back(test::leave());
        CHECK(table.play(steps) == Outcome::kLeave);
    }
}

// A game with two computer players, whose turns come after a first one's of eight steps out of everyone's way.
struct WithComputers : Table {
    explicit WithComputers(const std::filesystem::path &tmp) : Table(tmp, PlayerKind::kComputer1) {
        desk.menus().setTicked(Command::kFastGame, true);
        match.seats[0].place = 40;
    }
    Outcome play(const std::vector<test::Step> &then) {
        std::vector<test::Step> steps = {tap(key::kReturn), pause(3)};
        for (int place = 41; place <= 48; ++place)
            steps.push_back(square(place));
        steps.insert(steps.end(), {kDone, pause(2), kDone});
        steps.insert(steps.end(), then.begin(), then.end());
        return Table::play(steps);
    }
};

void testComputers(const std::filesystem::path &tmp) {
    // They go to the room off 122, suggest, and say who had a card, with the
    // Play menu closed to them; and nobody is told that it's their turn.
    WithComputers table(tmp);
    table.match.seats[1].place = 121;
    table.match.seats[1].cards.erase(table.match.seats[1].cards.begin()); // the room's, or they'd go elsewhere
    Outcome outcome = table.play({test::Step(choose(1)), click(200, 170), pause(3), shows("suspect 1 (Bo)"),
                                  shows("blames suspect"), shows("inside room 0"), shows("using weapon"),
                                  tap(key::kReturn), shows("of you knows."), tap(key::kReturn), test::leave()});
    CHECK(outcome == Outcome::kLeave && table.match.seats[1].place == 175);
    CHECK(table.match.history.size() == 1 && table.match.history[0].who == 1);

    // Called there, they say what they think of it.
    WithComputers called(tmp);
    called.match.seats[1].place = 175;
    called.match.seats[1].called = true;
    outcome = called.play({pause(3), shows("blames suspect"), tap(key::kReturn), shows("of you knows."),
                           tap(key::kReturn), shows("remarks \"remark "), tap(key::kReturn), test::leave()});
    CHECK(outcome == Outcome::kLeave && !called.match.seats[1].called);
    // Unless Comments is off.
    WithComputers quiet(tmp);
    quiet.desk.menus().setTicked(Command::kComments, false);
    quiet.match.seats[1].place = 175;
    quiet.match.seats[1].called = true;
    quiet.match.seats[2].place = 175;
    quiet.match.seats[2].called = true;
    outcome = quiet.play({pause(3), shows("blames suspect"), tap(key::kReturn), shows("of you knows."),
                          tap(key::kReturn), pause(3), shows("suspect 2"), shows("blames suspect"), test::leave()});
    CHECK(outcome == Outcome::kLeave && quiet.match.history.size() == 2);
}

void testComputerSnooping(const std::filesystem::path &tmp) {
    // The one way from 165 is to where they can; only a person is told.
    for (const bool person : {true, false}) {
        WithComputers table(tmp);
        table.match.seats[1].place = 165;
        std::vector<test::Step> steps = {pause(4)};
        if (person)
            steps.insert(steps.end(), {shows("suspect 1 peeks"), shows("at suspect 0."), tap(key::kReturn)});
        else // whose cards are fewer to know of
            table.match.seats[0].cards.clear();
        steps.insert(steps.end(), {pause(1), test::leave()});
        CHECK(table.play(steps) == Outcome::kLeave && table.match.seats[1].place != 165);
    }
}

} // namespace

static const test::Suite kSuite("cluemd.unit.turns", {
                                                         {"moving", testMoving},
                                                         {"suggesting", testSuggesting},
                                                         {"replying by hand", testReplyingByHand},
                                                         {"nobody answers", testNobodyAnswers},
                                                         {"snooping", testSnooping},
                                                         {"accusing", testAccusing},
                                                         {"dice on CGA", testCgaDice},
                                                         {"bell", testBell},
                                                         {"notes and cards", testNotesAndCards},
                                                         {"shortcuts", testShortcuts},
                                                         {"stopping behind", testStoppingBehind},
                                                         {"computers", testComputers},
                                                         {"a computer snooping", testComputerSnooping},
                                                     });
