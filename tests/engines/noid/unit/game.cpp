// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid in play, on made-up data: moving, the building, the score.

#include "engines/noid/game/game.h"
#include "tests/engines/noid/play.h"
#include "tests/support/test.h"

#include <initializer_list>

using namespace reluva;
using namespace reluva::noid;

namespace {

bool step(Game &game, std::initializer_list<Command> commands = {}) {
    return game.step(std::vector<Command>(commands));
}

// Frames until something's true; -1 if it never is.
template<typename Done>
int until(Game &game, Done done) {
    for (int i = 1; i <= 200; ++i) {
        step(game);
        if (done())
            return i;
    }
    return -1;
}

void testWalking(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    Game game(data);
    game.start();
    const Figure &p = game.player();
    CHECK(game.floor() == kStreet && p.x == 150 && p.y == 138 && p.animation == kStanding);
    CHECK(!step(game) && p.x == 150);
    step(game, {Command::kRight});
    CHECK(p.vx == 4 && p.x == 154 && p.animation == kWalking);
    step(game, {Command::kRight});
    CHECK(p.vx == 8 && p.x == 162 && p.animation == kRunning && p.step == 1);
    // At the top speed, it goes on without starting over.
    step(game, {Command::kRight});
    CHECK(p.vx == 8 && p.x == 170 && p.step == 2);
    step(game, {Command::kLeft, Command::kLeft});
    CHECK(p.vx == 0 && p.x == 170 && p.facing == 1 && p.animation == kStanding);
    step(game, {Command::kLeft});
    CHECK(p.vx == -4 && p.facing == -1 && p.animation == kWalking + 1);
    // The street ends at the left of the screen.
    CHECK(until(game, [&] { return p.vx == 0; }) == 42);
    CHECK(p.x == 0 && p.animation == kStanding + 1);
}

void testLeaping(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    Game game(data);
    game.start(1);
    const Figure &p = game.player();
    const int floorY = p.y;
    step(game, {Command::kJump});
    CHECK(p.animation == kJumping && p.step == 1 && p.x == 156 && p.y == floorY);
    std::vector<int> heights;
    for (int i = 0; i < 13; ++i) {
        step(game);
        heights.push_back(floorY - p.y);
    }
    CHECK(heights == (std::vector<int>{9, 18, 18, 18, 18, 18, 9, 0, 0, 0, 0, 0, 0}));
    CHECK(p.animation == kStanding && p.x == 150 + 14 * 6);

    // Rolling, the lower sprites are drawn lower.
    step(game, {Command::kRollLeft});
    CHECK(p.animation == kRolling + 1 && p.facing == -1 && p.y == floorY + 31 - test::kNoidRollH);
    CHECK(until(game, [&] { return p.animation == kStanding + 1; }) == 10 && p.y == floorY);

    // Moving, a leap is as fast as the player was, and turns with them.
    step(game, {Command::kRight, Command::kRight});
    step(game, {Command::kJumpLeft});
    CHECK(p.vx == -8 && p.facing == -1 && p.animation == kJumping + 1);
    // Nothing else can be started then, but a roll can follow.
    step(game, {Command::kRight, Command::kUse, Command::kJump});
    CHECK(p.vx == -8 && p.animation == kJumping + 1);
    step(game, {Command::kRoll});
    CHECK(until(game, [&] { return p.animation == kRolling + 1; }) == 7);
    CHECK(p.step == 5 && p.vy == 0);
    step(game, {Command::kJump});
    CHECK(until(game, [&] { return p.animation == kJumping + 1; }) == 4 && p.vy == -9);
    // Any other key after it, and it doesn't.
    step(game, {Command::kRoll, Command::kOther});
    CHECK(until(game, [&] { return p.animation != kJumping + 1; }) == 11 && p.animation == kRunning + 1);
}

void testTurningAway(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    Game game(data);
    game.start(1);
    const Figure &p = game.player();
    step(game, {Command::kUse});
    CHECK(p.animation == kTurningAway && p.x == 146);
    CHECK(until(game, [&] { return p.animation == kStanding; }) == 10 && p.x == 150);
    // Not while walking.
    step(game, {Command::kRight, Command::kUse});
    CHECK(p.animation == kWalking);
}

void testClimbing(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    Game game(data);
    game.start();
    const Figure &p = game.player();
    step(game, {Command::kRight, Command::kRight});
    std::vector<std::pair<int, int>> way;
    std::vector<int> ways;
    for (int i = 0; i < 2000 && game.floor() < kRoof; ++i) {
        const bool arrived = step(game);
        if (arrived)
            CHECK(p.storey == 1 && (game.floor() == kRoof ? p.x == 256 : p.x == -50));
        if (arrived && game.floor() == 1)
            i = 0;
        if (arrived && game.floor() == 2)
            ways.push_back(i);
        if (way.empty() || way.back() != std::pair(game.floor(), p.storey))
            way.emplace_back(game.floor(), p.storey);
    }
    // Three storeys: right, left, right again.
    CHECK(ways == (std::vector<int>{142}));
    CHECK(way.size() == 32 && way[1] == std::pair(1, 1) && way[2] == std::pair(1, 2) && way[3] == std::pair(1, 3) &&
          way[4] == std::pair(2, 1) && way.back() == std::pair(kRoof, 1));
    // Onto the roof the player comes the other way, to its far side, and
    // back down through its only door.
    CHECK(p.y == 145 && p.facing == -1 && p.vx == -8);
    CHECK(until(game, [&] { return p.vx == 0; }) > 0 && p.x == 0);
    step(game, {Command::kRight, Command::kRight});
    CHECK(until(game, [&] { return game.floor() == 10; }) > 0 && p.storey == 3 && p.x == 340 && p.vx == -8);
    CHECK(until(game, [&] { return p.storey == 2; }) > 0 && p.facing == 1 && p.x == -20);
    CHECK(until(game, [&] { return p.storey == 1; }) > 0 && p.facing == -1 && p.x == 320);
    CHECK(until(game, [&] { return game.floor() == 9; }) > 0 && p.storey == 3);
}

void testDoors(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    Game game(data);
    game.start(1);
    Figure &p = game.player();
    // By a door, Up and Down take the stairs: the way up's by turns on the right and the left.
    p.x = 284;
    step(game, {Command::kUp});
    CHECK(p.vx == 4 && p.animation == kWalking);
    step(game, {Command::kDown, Command::kDown});
    CHECK(p.vx == -4);
    p.storey = 2;
    p.x = 4;
    step(game, {Command::kDown, Command::kDown});
    CHECK(p.vx == 4);
    // Elsewhere, they jump and roll.
    p.x = 150;
    step(game, {Command::kUp});
    CHECK(p.animation == kJumping);

    game.start(1);
    game.doors().shutRight[0] = true;
    step(game, {Command::kRight, Command::kRight});
    CHECK(until(game, [&] { return p.vx == 0; }) == 16 && p.x == 280 && p.animation == kStanding);
    step(game, {Command::kJump});
    CHECK(p.x == 280 && p.animation == kStanding);
    game.doors().shutLeft[0] = true;
    step(game, {Command::kRollLeft});
    CHECK(p.animation == kRolling + 1);
    p.x = 14;
    step(game);
    CHECK(p.x == 12 && p.animation == kStanding + 1);
}

void testScore(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    Game game(data);
    game.start(1);
    Figure &p = game.player();
    const auto climb = [&] {
        p.x = 338;
        p.storey = 3;
        p.vx = 8;
        p.facing = 1;
        return step(game);
    };
    // A floor higher than any before is worth 150, counted up to.
    CHECK(climb() && game.floor() == 2);
    std::vector<int> shown = {game.status().score};
    for (int i = 0; i < 11; ++i) {
        step(game);
        shown.push_back(game.status().score);
    }
    CHECK(shown == (std::vector<int>{62, 71, 80, 89, 98, 107, 116, 125, 134, 143, 150, 150}));
    p.x = -49;
    p.storey = 1;
    p.vx = -8;
    CHECK(step(game) && game.floor() == 1);
    CHECK(climb() && game.floor() == 2 && game.status().score == 150);
    game.start();
    CHECK(game.status().score == 0 && game.floor() == kStreet);
}

void testPicture(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    Game game(data);
    game.start(1);
    Figure &p = game.player();
    const Picture arrival = game.arrival();
    CHECK(arrival.at(100, 100) == 2 && arrival.at(201, 161) == test::kNoidFurniture);
    CHECK(game.picture().at(160, 150) == test::kNoidPlayer && game.picture(false).at(160, 150) == 2);
    // The furniture is in front of the player, and so are the doors.
    p.x = 192;
    CHECK(game.picture().at(195, 161) == test::kNoidPlayer && game.picture().at(201, 161) == test::kNoidFurniture);
    // Nobody is seen at the very sides, where the white marks are.
    p.x = 310;
    const Picture side = game.picture();
    CHECK(side.at(311, 170) == test::kNoidPlayer && side.at(312, 170) == 2);
    CHECK(side.at(0, 145 + 1) == 15 && side.at(7, 145 + 2) == 15 && side.at(8, 145 + 1) == 2);
    CHECK(side.at(319, 145 + 1) == 15 && side.at(0, 145) == 2 && side.at(0, 145 + 3) == 2);
    // The way down from the storey in the middle is on the right.
    p.storey = 2;
    CHECK(game.picture().at(0, 86 + 21) == 15);
    // On the street they're seen up to the left side, and there are no marks.
    game.start();
    p.x = 0;
    CHECK(game.picture().at(0, 150) == test::kNoidPlayer && game.picture().at(319, 150) == 1);
}

void testStatusBar(const std::filesystem::path &) {
    const GameData data = test::makeNoidData();
    Status status;
    status.score = 1042;
    status.lives = 3;
    status.avoiders = 1;
    status.minutes = 27;
    status.seconds = 9;
    Picture screen = Picture::blank(kScreenW, kScreenH);
    drawStatusBar(screen, data, status);
    const auto digitAt = [&](int x) { return screen.at(x, 190) - 1; };
    CHECK(digitAt(4) == -1 && digitAt(18) == 1 && digitAt(30) == 0 && digitAt(42) == 4 && digitAt(54) == 2);
    CHECK(digitAt(166) == 2 && digitAt(180) == 7 && digitAt(202) == 0 && digitAt(216) == 9);
    // Two pizzas, besides the one being taken up, and one Noid Avoider.
    CHECK(screen.at(76 + 15, 186) == 9 && screen.at(76 + 16, 186) == 0);
    CHECK(screen.at(116 + 7, 186) == 9 && screen.at(116 + 8, 189) == 0);
    status.score = 0;
    drawStatusBar(screen, data, status);
    CHECK(digitAt(54) == 0);
}

} // namespace

static const test::Suite kSuite("noid.unit.game", {{"walking", testWalking},
                                                   {"leaping", testLeaping},
                                                   {"turning away", testTurningAway},
                                                   {"climbing", testClimbing},
                                                   {"doors", testDoors},
                                                   {"score", testScore},
                                                   {"picture", testPicture},
                                                   {"status bar", testStatusBar}});
