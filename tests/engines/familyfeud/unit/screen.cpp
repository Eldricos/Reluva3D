// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What's drawn on the game's screen, and where
// (docs/engines/familyfeud/systems/screens.md), with pictures and letters
// made up here.

#include "engines/familyfeud/render/screen.h"
#include "tests/engines/familyfeud/install.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::familyfeud;

namespace {

GameData madeUp(const std::filesystem::path &tmp) {
    GameData data;
    test::makeFamilyFeud(tmp / "game");
    CHECK(!data.open(tmp / "game"));
    return data;
}

/** A box, its last column and row in it. */
struct Box {
    int left = kScreenW;
    int top = kScreenH;
    int right = -1;
    int bottom = -1;
    bool operator==(const Box &) const = default;
};

/** What of a screen isn't as it was. */
Box changed(const Surface &before, const Surface &after) {
    Box box;
    for (int y = 0; y < after.h; ++y)
        for (int x = 0; x < after.w; ++x)
            if (before.row(y)[x] != after.row(y)[x])
                box = {std::min(box.left, x), std::min(box.top, y), std::max(box.right, x), std::max(box.bottom, y)};
    return box;
}

bool within(const Box &box, const Box &room) {
    return box.right >= 0 && box.left >= room.left && box.top >= room.top && box.right <= room.right &&
           box.bottom <= room.bottom;
}

void testFills(const std::filesystem::path &tmp) {
    const GameData data = madeUp(tmp);
    Screen screen(data, false);
    const Surface empty = screen.picture();
    CHECK(std::ranges::all_of(empty.pixels, [](uint8_t p) { return p == 0; }));
    screen.fill(10, 20, 12, 21, Ink::kRed);
    CHECK(changed(empty, screen.picture()) == Box({10, 20, 12, 21}) && screen.picture().row(21)[12] == 2);
    screen.clear();
    screen.fill(-5, -5, kScreenW + 5, kScreenH + 5, Ink::kGreen);
    CHECK(std::ranges::all_of(screen.picture().pixels, [](uint8_t p) { return p == 1; }));
    const Surface green = screen.picture();
    screen.clearLine(5, 30, 100);
    CHECK(changed(green, screen.picture()) == Box({5, 92, 30, 100}));
    screen.clear();
    screen.cursor(40, 100);
    CHECK(changed(empty, screen.picture()) == Box({40, 93, 47, 100}) && screen.picture().row(93)[40] == 3);
    screen.cursor(40, 100, Ink::kBlack);
    CHECK(screen.picture().pixels == empty.pixels);
}

void testLetters(const std::filesystem::path &tmp) {
    const GameData data = madeUp(tmp);
    Screen written(data, false);
    written.write("A BC", Ink::kYellow, 30, 100);
    Screen apart(data, false);
    apart.letter('A', Ink::kYellow, 30, 100);
    apart.letter('B', Ink::kYellow, 43, 100);
    apart.letter('C', Ink::kYellow, 52, 100);
    CHECK(changed(Screen(data, false).picture(), written.picture()).right >= 52);
    CHECK(written.picture().pixels == apart.picture().pixels);

    // The small ones are as wide as they are, and one more.
    Screen small(data, false);
    small.writeSmall("A B", Ink::kRed, 30, 100);
    Screen smallApart(data, false);
    smallApart.writeSmall("A", Ink::kRed, 30, 100);
    smallApart.writeSmall("B", Ink::kRed, 30 + data.smallFont().width('A') + 1 + 4, 100);
    CHECK(small.picture().pixels == smallApart.picture().pixels);
}

void testBoard(const std::filesystem::path &tmp) {
    const GameData data = madeUp(tmp);
    Screen screen(data, false);
    screen.board(7);
    const Surface covered = screen.picture();
    CHECK(within(changed(Screen(data, false).picture(), covered), {0, 0, kScreenW - 1, 69}));

    // The eighth place is the second of the right-hand column.
    screen.openAnswer(7, {"THIS~OR THAT", 45});
    const Box opened = changed(covered, screen.picture());
    CHECK(opened.left >= 160 && within(opened, {160, 20, 300, 35}));
    screen.keepBoard();
    const Surface kept = screen.picture();
    screen.crosses(3);
    CHECK(screen.picture().pixels != kept.pixels);
    screen.fill(0, 0, kScreenW - 1, kScreenH - 1, Ink::kRed);
    screen.putBoardBack();
    CHECK(std::equal(kept.pixels.begin(), kept.pixels.begin() + 70 * kept.pitch, screen.picture().pixels.begin()));
    CHECK(screen.picture().row(70)[0] == uint8_t(Ink::kRed));

    // Three digits fit in a window; a longer number isn't shown. The
    // made-up letters are a row higher than the game's.
    screen.clearScores();
    const Surface cleared = screen.picture();
    screen.pot(1000);
    screen.score(1, 1000);
    CHECK(screen.picture().pixels == cleared.pixels);
    screen.pot(150);
    CHECK(within(changed(cleared, screen.picture()), {140, 8, 181, 15}));
    screen.clearScores();
    screen.score(1, 75);
    CHECK(changed(cleared, screen.picture()).left >= 140);
}

void testStrikes(const std::filesystem::path &tmp) {
    const GameData data = madeUp(tmp);
    Screen screen(data, false);
    const Surface empty = screen.picture();
    screen.strikeMark(0);
    CHECK(changed(empty, screen.picture()) == Box({292, 75, 302, 85}));
    screen.strikeMark(2);
    CHECK(changed(empty, screen.picture()) == Box({266, 75, 302, 85}));
    screen.clearStrikeMarks();
    CHECK(screen.picture().pixels == empty.pixels);

    // One cross is in the middle; two leave it free, and three fill all.
    Surface crosses[3];
    for (int strikes = 1; strikes <= 3; ++strikes) {
        Screen struck(data, false);
        struck.crosses(strikes);
        crosses[strikes - 1] = struck.picture();
    }
    const Box one = changed(empty, crosses[0]);
    const Box two = changed(empty, crosses[1]);
    CHECK(two.left < one.left && two.right > one.right && changed(empty, crosses[2]) == two);
    const int middle = (one.left + one.right) / 2;
    CHECK(
        std::ranges::all_of(std::vector<int>{one.top, one.bottom}, [&](int y) { return !crosses[1].row(y)[middle]; }));
}

void testFamilies(const std::filesystem::path &tmp) {
    const GameData data = madeUp(tmp);
    Screen screen(data, false);
    screen.familyAtDesk(1);
    const Surface stands = screen.picture();
    // A frame is counted through all ten people: these are the sixth's second and first.
    screen.frame(5 * test::kMadeUpFrames + 1);
    const PictureSpec &place = data.program().people()[5].picture;
    CHECK(within(changed(stands, screen.picture()), {place.x, place.y, place.x + 15, place.y + 7}));
    screen.frame(5 * test::kMadeUpFrames);
    CHECK(screen.picture().pixels == stands.pixels);
    screen.frame(5 * test::kMadeUpFrames + 1);
    screen.member(1, 0);
    CHECK(screen.picture().pixels == stands.pixels);

    // A name on the desk is red, or black for a screen without colours.
    for (const bool mono : {false, true}) {
        Screen desk(data, mono);
        desk.fill(0, 138, kScreenW - 1, 146, Ink::kYellow);
        const Surface bare = desk.picture();
        desk.deskName("ONES");
        const Box name = changed(bare, desk.picture());
        CHECK(std::abs(name.left + name.right - kScreenW) < 12);
        CHECK((std::ranges::count(desk.picture().pixels, uint8_t(Ink::kRed)) == 0) == mono);
        desk.clearDeskName("ONES");
        CHECK(desk.picture().pixels == bare.pixels);
    }

    Screen faceOff(data, false);
    faceOff.faceOff(3);
    const Surface waiting = faceOff.picture();
    faceOff.ringing(3, 1);
    CHECK(faceOff.picture().pixels != waiting.pixels);
}

void testFastMoney(const std::filesystem::path &tmp) {
    const GameData data = madeUp(tmp);
    // Ten places are covered: the last of each column isn't used.
    Screen all(data, false);
    all.board(12);
    Screen screen(data, false);
    screen.fastMoneyBoard();
    CHECK(changed(all.picture(), screen.picture()).top >= 56 && changed(all.picture(), screen.picture()).bottom <= 63);

    // A single digit is further right than two, unless it's to be where two
    // would. The made-up letters are larger than the game's.
    const Surface board = screen.picture();
    Surface opened[3];
    const std::pair<int, bool> kPoints[] = {{7, false}, {7, true}, {71, false}};
    for (size_t i = 0; i < std::size(opened); ++i) {
        Screen open(data, false);
        open.fastMoneyBoard();
        open.openFastMoneyPlace(8, "", kPoints[i].first, kPoints[i].second);
        opened[i] = open.picture();
        CHECK(within(changed(board, opened[i]), {160, 32, 295, 40}));
    }
    CHECK(changed(opened[1], opened[2]).left > changed(opened[0], opened[1]).left);

    // The second member stands as the first does, on the other side; some higher up.
    const Surface empty = Screen(data, false).picture();
    for (const int member : {0, 1}) {
        Box at[2];
        for (const int player : {0, 1}) {
            Screen stands(data, false);
            stands.fastMoneyMember(1, member, player);
            at[player] = changed(empty, stands.picture());
        }
        CHECK(at[1].left - at[0].left == 168 && at[1].top == at[0].top);
        CHECK(at[0].top == data.program().people()[size_t(5 + member)].picture.y - (member == 1 ? 8 : 0));
    }

    screen.fill(0, 70, kScreenW - 1, kScreenH - 1, Ink::kRed);
    screen.banner(true);
    CHECK(screen.picture().row(71)[0] == 2 && screen.picture().row(72)[0] == 0 && screen.picture().row(160)[0] == 2);
    const Surface big = screen.picture();
    screen.banner(false);
    CHECK(within(changed(big, screen.picture()), {36, 100, 283, 129}));
}

} // namespace

static const test::Suite kSuite("familyfeud.unit.screen", {{"fills", testFills},
                                                           {"letters", testLetters},
                                                           {"the board", testBoard},
                                                           {"strikes", testStrikes},
                                                           {"families", testFamilies},
                                                           {"Fast Money", testFastMoney}});
