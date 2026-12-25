// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wheel of Fortune's screen, with files made up here. That it's drawn as
// the original does is checked with its own files, by hand:
// docs/engines/wof/TESTING.md.

#include "engines/wof/game/screen.h"
#include "engines/wof/game/shapes.h"
#include "engines/wof/game/steps.h"
#include "tests/engines/wof/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <set>

using namespace reluva;
using namespace reluva::wof;

namespace {

const std::array<std::string, kBoardRows> kRows = {"   A         ", "         A   ", "   A-B'     ", "             "};

struct Files {
    explicit Files(const std::filesystem::path &folder) {
        test::makeWof(folder);
        CHECK(!data.open(folder));
    }
    GameData data;
};

void drawBoard(Screen &screen, int round = 0) {
    uint32_t seed = 1;
    screen.drawBoard(kRows, "WORDS", round, seed);
}

void run(const Steps &steps) {
    for (const Step &step : steps)
        step.draw();
}

int ticksOf(const Steps &steps) {
    int ticks = 0;
    for (const Step &step : steps)
        ticks += step.ticks;
    return ticks;
}

int pixelAt(const Screen &screen, int x, int y) {
    return *draw::at(screen.surface(), x, y);
}

void testRound() {
    Surface surface;
    draw::create(surface, 141, 121);
    fillRound(surface, 70, 60, 68, kGreen);
    // Half its width, at some rows from its middle.
    const auto half = [&](int up) {
        const uint8_t *row = surface.row(60 - up);
        CHECK(std::equal(row, row + surface.w, surface.row(60 + up)));
        const int across = int(std::count(row, row + surface.w, uint8_t(kGreen)));
        CHECK(across == 0 || (row[70 - across / 2] == kGreen && row[70 + across / 2] == kGreen));
        return across / 2;
    };
    CHECK(half(0) == 68 && half(46) == 39 && half(55) == 13 && half(56) == 3);
    for (int up = 1; up <= 56; ++up)
        CHECK(half(up) <= half(up - 1));
    CHECK(half(57) == 0 && surface.row(3)[70] == kBlack);

    // Off the surface, and with no size.
    fillRound(surface, 0, 0, 68, kRed);
    CHECK(surface.row(0)[0] == kRed && surface.row(0)[68] == kRed);
    const Surface before = surface;
    fillRound(surface, 70, 60, 0, kYellow);
    CHECK(surface.pixels == before.pixels);
}

void testWrite() {
    Surface one;
    Surface other;
    draw::create(one, 60, 20);
    draw::create(other, 60, 20);
    write(one, 3, 10, "A B", kRed, kNarrowSpaces);
    write(other, 3, 10, "A", kRed, kWideSpaces);
    write(other, 17, 10, "B", kRed, kWideSpaces);
    CHECK(one.pixels == other.pixels);
    // Capitals stand on the row given.
    CHECK(std::count(one.row(10), one.row(10) + 60, uint8_t(kRed)) > 0);
    CHECK(std::count(one.row(11), one.row(11) + 60, uint8_t(kRed)) == 0);
}

void testBoard(const std::filesystem::path &tmp) {
    const Files files(tmp / "game");
    Screen screen(files.data);
    drawBoard(screen);
    // Hidden, shown from the start, and empty.
    CHECK(pixelAt(screen, 56 + 3 * 16, 28) == kYellow && pixelAt(screen, 56 + 3 * 16 + 6, 34) == kRed);
    CHECK(pixelAt(screen, 56 + 4 * 16 + 1, 28 + 2 * 15 + 1) == kYellow);
    CHECK(pixelAt(screen, 56 + 5 * 16, 28) == kGreen && pixelAt(screen, 56 + 5 * 16 + 1, 29) == kBlack);
    int dots = 0;
    for (int y = 1; y < 12; ++y) {
        for (int x = 1; x < 12; ++x) {
            const int dot = pixelAt(screen, 56 + 5 * 16 + x, 28 + y);
            CHECK(dot == pixelAt(screen, 56 + 6 * 16 + x, 28 + 15 + y));
            CHECK(dot == kBlack || (x > 1 && x < 11 && y > 1 && y < 11));
            dots += dot == kGreen;
        }
    }
    CHECK(dots > 0 && dots <= 14);

    // The round shows in the three rounds alone.
    const Surface first = screen.surface();
    drawBoard(screen, 1);
    CHECK(screen.surface().pixels != first.pixels);
    drawBoard(screen, 3);
    CHECK(pixelAt(screen, 0, 0) == kBlack &&
          std::count(screen.surface().row(5), screen.surface().row(5) + 40, 0) == 40);

    screen.drawAlphabet();
    screen.eraseFromAlphabet('A');
    screen.eraseFromAlphabet('Z');
    for (int y = 104; y < 112; ++y) {
        CHECK(std::count(screen.surface().row(y), screen.surface().row(y) + 9, 0) == 9);
        CHECK(std::count(screen.surface().row(y) + 201, screen.surface().row(y) + 209, 0) == 8);
    }
}

void testReveal(const std::filesystem::path &tmp) {
    const Files files(tmp / "game");
    Screen screen(files.data);
    drawBoard(screen);
    const Steps called = screen.reveal(kRows, "A", Reveal::kCalled);
    // From the left: the two in column 3, for one walk of 19 steps, then column 9's after 25 more;
    // that's nearer the right, where she goes in 29.
    CHECK(ticksOf(called) == 3 * (16 + 64) + (19 + 25 + 29 + 1) * 8 + 32);
    CHECK(std::count_if(called.begin(), called.end(), [](const Step &s) { return s.sound == TuneId::kDing; }) == 3);
    run(called);
    const Surface after = screen.surface();
    CHECK(pixelAt(screen, 56 + 9 * 16 + 1, 28 + 15 + 1) == kYellow);
    CHECK(pixelAt(screen, 56 + 5 * 16 + 6, 28 + 2 * 15 + 1) == kRed);

    // What she walked past is as it was: the same as a new board with her at the right, and the letters lit.
    drawBoard(screen);
    int differ = 0;
    std::set<std::pair<int, int>> squares;
    for (int y = 0; y < after.h; ++y) {
        for (int x = 0; x < after.w; ++x) {
            if (pixelAt(screen, x, y) == *draw::at(after, x, y))
                continue;
            ++differ;
            squares.insert({(x - 56) / 16, (y - 28) / 15});
        }
    }
    CHECK(differ > 0 && squares == (std::set<std::pair<int, int>>{{3, 0}, {3, 2}, {9, 1}}));

    // From the right she turns for longer, and starts with the last column; the rest come without a sound.
    const Steps rest = screen.reveal(kRows, "AB", Reveal::kRest);
    CHECK(std::none_of(rest.begin(), rest.end(), [](const Step &s) { return s.sound.has_value(); }));
    CHECK(ticksOf(rest) == 4 * 64 + ((72 - 53 + 1) + (53 - 37 + 1) + (37 - 29 + 1) + (29 - 2 + 1) + 1) * 8);
    run(rest);
    // The chosen ding before they light. She's back at the left.
    const Steps chosen = screen.reveal(kRows, "B", Reveal::kChosen);
    CHECK(chosen[0].sound == TuneId::kDing && chosen[0].ticks == 16);
    CHECK(ticksOf(chosen) == 16 + (28 - 2 + 1) * 8 + 64 + (28 - 2 + 1 + 1) * 8);

    // One that isn't there: she stays if it was called, and steps aside if not.
    CHECK(ticksOf(screen.reveal(kRows, "Q", Reveal::kCalled)) == 32);
    const Steps aside = screen.reveal(kRows, "", Reveal::kRest);
    CHECK(ticksOf(aside) == 16);
    // Facing away from the board, at either side: each made-up picture of her is all one colour, its number's.
    const auto facing = [&screen](const Steps &steps, int place) {
        steps[0].draw();
        return pixelAt(screen, place * 4, 34);
    };
    drawBoard(screen);
    CHECK(facing(screen.leaveBoard(), Hostess::kLeft) == (kWalkLeft & 3));
    run(screen.reveal(kRows, "A", Reveal::kCalled));
    CHECK(facing(screen.leaveBoard(), Hostess::kRight) == (kWalkRight & 3));
}

void testSpin(const std::filesystem::path &tmp) {
    int ticks = 0;
    for (int step = 0; step < kSpinSteps; ++step) {
        CHECK(step == 0 || spinTicks(step) >= spinTicks(step - 1));
        ticks += spinTicks(step);
    }
    CHECK(spinTicks(0) == 3 && spinTicks(kSpinSteps - 1) == 14 && ticks == 501);

    const Files files(tmp / "game");
    Screen screen(files.data);
    drawBoard(screen);
    screen.drawChecks();
    CHECK(pixelAt(screen, 0, 120) == kRed && pixelAt(screen, 1, 120) == kGreen && pixelAt(screen, 1, 121) == kRed);
    screen.introduceWheel(1);
    CHECK(pixelAt(screen, 71, 195) == 0 && pixelAt(screen, 72, 122) == files.data.wedges[1][0].pixels[0]);
    const Surface before = screen.surface();
    Steps steps = screen.spin(1, 1);
    CHECK(steps.size() == size_t(kSpinSteps) && steps[0].sound == TuneId::kTick && !steps.back().sound);
    CHECK(ticksOf(steps) == ticks - spinTicks(0));
    run(steps);
    CHECK(screen.wheel() == 48 - 71 % 48 && pixelAt(screen, 0, 124) == screen.wheel() % 4);
    CHECK(pixelAt(screen, 72, 122) == files.data.wedges[1][size_t(wedgeAt(screen.wheel()))].pixels[0]);
    // The next goes on from there, and she's as she was.
    run(screen.spin(1, 24));
    CHECK(screen.wheel() == 25);
    CHECK(std::equal(before.pixels.begin(), before.pixels.begin() + ptrdiff_t(120) * before.w,
                     screen.surface().pixels.begin()));
}

void testScores(const std::filesystem::path &tmp) {
    const Files files(tmp / "game");
    Screen screen(files.data);
    Players players = {Player{"ANN", false, 1200, 0, 2}, Player{"BO", false, 0, 34567, 0}, Player{"CY", true, 5, 1, 0}};
    screen.drawScores(players);
    const Surface before = screen.surface();
    CHECK(pixelAt(screen, 96, 147) == kRed && pixelAt(screen, 196, 157) == kYellow &&
          pixelAt(screen, 246, 167) == kGreen);
    CHECK(pixelAt(screen, 297, 147) == kRed && pixelAt(screen, 297, 157) == kBlack);
    // Nobody's turn, then the second player's, then nobody's.
    screen.drawTurn(players, 1);
    CHECK(pixelAt(screen, 96, 147) == kRed && pixelAt(screen, 96, 157) == kGreen);
    screen.drawTurn(players, -1);
    CHECK(screen.surface().pixels == before.pixels);
    // Free spins won, then used.
    players[1].freeSpins = 1;
    screen.drawFreeSpins(players, 1);
    CHECK(pixelAt(screen, 297, 157) == kRed && pixelAt(screen, 306, 157) == kBlack);
    players[1].freeSpins = 0;
    screen.drawFreeSpins(players, 1);
    CHECK(screen.surface().pixels == before.pixels);
    // One score changes, and nothing else.
    players[0].score = 0;
    players[1].score = 999;
    screen.drawScore(players, 0);
    int black = 0;
    for (int y = 147; y < 156; ++y)
        black += int(std::count(screen.surface().row(y) + 196, screen.surface().row(y) + 245, uint8_t(kBlack)));
    CHECK(black == 0);
    CHECK(std::equal(before.row(157), before.row(157) + before.w, screen.surface().row(157)));
}

void testWords(const std::filesystem::path &tmp) {
    const Files files(tmp / "game");
    Screen screen(files.data);
    screen.say("ONE LINE");
    CHECK(pixelAt(screen, 96, 177) == kYellow && pixelAt(screen, 306, 196) == kYellow);
    CHECK(pixelAt(screen, 307, 196) == kBlack && pixelAt(screen, 96, 197) == kBlack);
    // The brackets are a letter further for a consonant.
    Surface said = screen.surface();
    screen.answerQuestion('E', true);
    CHECK(pixelAt(screen, 214, 184) == kBlack && *draw::at(said, 214, 184) == kYellow);
    screen.surface() = said;
    screen.answerQuestion('K', false);
    CHECK(pixelAt(screen, 214, 184) == kYellow && pixelAt(screen, 222, 184) == kBlack);

    screen.say("TWO", "LINES");
    said = screen.surface();
    for (const Choice choice : {Choice::kSpin, Choice::kVowel, Choice::kSolve, Choice::kYes, Choice::kNo}) {
        screen.mark(choice);
        CHECK(screen.surface().pixels != said.pixels);
        screen.mark(choice);
        CHECK(screen.surface().pixels == said.pixels);
    }
    screen.markTotal(2);
    CHECK(pixelAt(screen, 196, 167) == 3 - *draw::at(said, 196, 167));
    screen.markTotal(2);
    CHECK(screen.surface().pixels == said.pixels);

    screen.startClock(10);
    screen.setClock(9);
    said = screen.surface();
    screen.startClock(9);
    CHECK(screen.surface().pixels == said.pixels);
    screen.clearClock();
    for (int y = 112; y < 122; ++y)
        CHECK(std::count(screen.surface().row(y), screen.surface().row(y) + 320, uint8_t(kBlack)) == 320);

    screen.sayAtFoot("ONE", "TWO");
    CHECK(pixelAt(screen, 0, 179) == kYellow && pixelAt(screen, 319, 199) == kYellow);
}

void testLeaving(const std::filesystem::path &tmp) {
    const Files files(tmp / "game");
    Screen screen(files.data);
    drawBoard(screen);
    const Surface before = screen.surface();
    screen.askToLeave();
    CHECK(pixelAt(screen, 56, 28) == kYellow && pixelAt(screen, 261, 86) == kYellow);
    CHECK(pixelAt(screen, 262, 86) == *draw::at(before, 262, 86));
    // The board comes back without the hostess, who's drawn again as she moves.
    screen.restoreBoard();
    const Surface empty = screen.surface();
    CHECK(empty.pixels != before.pixels);
    for (int y = 0; y < before.h; ++y)
        CHECK(std::equal(before.row(y) + 40, before.row(y) + before.w, empty.row(y) + 40));
    // She leaves by the side she's on.
    const Steps steps = screen.leaveBoard();
    CHECK(ticksOf(steps) == 16);
    run(steps);
    CHECK(screen.surface().pixels == before.pixels);
}

void testAnswer(const std::filesystem::path &tmp) {
    const Files files(tmp / "game");
    Screen screen(files.data);
    screen.drawAnswer(kRows, [](int column, int row) { return column != 9 || row != 1; });
    const Surface before = screen.surface();
    CHECK(pixelAt(screen, 96, 120) == kGreen && pixelAt(screen, 295, 120) == kBlack);
    screen.drawCursor(9, 1);
    CHECK(screen.surface().pixels != before.pixels);
    screen.eraseCursor(9, 1);
    CHECK(screen.surface().pixels == before.pixels);
    screen.drawCursor(9, 1);
    screen.drawTyped(9, 1, 'Q');
    CHECK(screen.surface().pixels != before.pixels);
    screen.drawGap(9, 1);
    CHECK(screen.surface().pixels == before.pixels);
}

void testSteps() {
    CHECK(ticksToMs(0) == 0 && ticksToMs(1) == 16 && ticksToMs(64) == 1000 && ticksToMs(64 * 3600) == 3599910);
    std::string log;
    StepPlayer player([&](TuneId id) { log += id == TuneId::kDing ? "!" : "."; });
    player.update(5);
    CHECK(!player.playing() && log.empty());
    const auto say = [&](const char *what) { return [&log, what] { log += what; }; };
    player.start({{say("a"), 3, TuneId::kDing}, {say("b")}, {say("c"), 5, TuneId::kTick}}, 10);
    CHECK(log.empty() && player.playing());
    player.update(12);
    CHECK(log == "a!" && player.playing());
    player.update(13);
    CHECK(log == "a!bc." && player.playing());
    player.update(17);
    CHECK(player.playing());
    player.update(18);
    CHECK(!player.playing() && player.end() == 18);
    // A late look catches up; a new start and a stop leave out what's to come.
    log.clear();
    player.start({{say("a"), 3}, {say("b"), 3}, {say("c"), 3}}, 0);
    player.update(50);
    CHECK(log == "abc" && !player.playing() && player.end() == 9);
    player.start({{say("d"), 3}, {say("e")}}, 60);
    player.start({{say("f"), 3}, {say("g")}}, 60);
    player.update(60);
    player.stop();
    player.update(90);
    CHECK(log == "abcf" && !player.playing());
    StepPlayer silent;
    silent.start({{say("h"), 0, TuneId::kDing}}, 0);
    silent.update(0);
    CHECK(log == "abcfh" && !silent.playing());
}

} // namespace

static const test::Suite kSuite("wof.unit.screen", {{"rounds", [](const std::filesystem::path &) { testRound(); }},
                                                    {"writing", [](const std::filesystem::path &) { testWrite(); }},
                                                    {"the board", testBoard},
                                                    {"the hostess", testReveal},
                                                    {"the wheel", testSpin},
                                                    {"scores", testScores},
                                                    {"words", testWords},
                                                    {"solving", testAnswer},
                                                    {"leaving", testLeaving},
                                                    {"steps", [](const std::filesystem::path &) { testSteps(); }}});
