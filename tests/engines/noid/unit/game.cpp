// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid in play, on made-up data: moving, the building, the score.

#include "engines/noid/game/game.h"
#include "tests/engines/noid/play.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::noid;

namespace {

using Play = test::NoidPlay;

void testWalking(const std::filesystem::path &) {
    Play play;
    const Game &game = play.game;
    const Figure &p = play.p;
    CHECK(game.floor() == kStreet && p.x == 150 && p.y == 138 && p.animation == kStanding);
    CHECK(!play.step() && p.x == 150);
    play.step({Command::kRight});
    CHECK(p.vx == 4 && p.x == 154 && p.animation == kWalking);
    play.step({Command::kRight});
    CHECK(p.vx == 8 && p.x == 162 && p.animation == kRunning && p.step == 1);
    // At the top speed, it goes on without starting over.
    play.step({Command::kRight});
    CHECK(p.vx == 8 && p.x == 170 && p.step == 2);
    play.step({Command::kLeft, Command::kLeft});
    CHECK(p.vx == 0 && p.x == 170 && p.facing == 1 && p.animation == kStanding);
    play.step({Command::kLeft});
    CHECK(p.vx == -4 && p.facing == -1 && p.animation == kWalking + 1);
    // The street ends at the left of the screen.
    CHECK(play.until([&] { return p.vx == 0; }) == 42);
    CHECK(p.x == 0 && p.animation == kStanding + 1);
}

void testLeaping(const std::filesystem::path &) {
    Play play(1);
    const Figure &p = play.p;
    const int floorY = p.y;
    play.step({Command::kJump});
    CHECK(p.animation == kJumping && p.step == 1 && p.x == 156 && p.y == floorY);
    std::vector<int> heights;
    for (int i = 0; i < 13; ++i) {
        play.step();
        heights.push_back(floorY - p.y);
    }
    CHECK(heights == (std::vector<int>{9, 18, 18, 18, 18, 18, 9, 0, 0, 0, 0, 0, 0}));
    CHECK(p.animation == kStanding && p.x == 150 + 14 * 6);

    // Rolling, the lower sprites are drawn lower.
    play.step({Command::kRollLeft});
    CHECK(p.animation == kRolling + 1 && p.facing == -1 && p.y == floorY + 31 - test::kNoidRollH);
    CHECK(play.until([&] { return p.animation == kStanding + 1; }) == 10 && p.y == floorY);

    // Moving, a leap is as fast as the player was, and turns with them.
    play.step({Command::kRight, Command::kRight});
    play.step({Command::kJumpLeft});
    CHECK(p.vx == -8 && p.facing == -1 && p.animation == kJumping + 1);
    // Nothing else can be started then, but a roll can follow.
    play.step({Command::kRight, Command::kUse, Command::kJump});
    CHECK(p.vx == -8 && p.animation == kJumping + 1);
    play.step({Command::kRoll});
    CHECK(play.until([&] { return p.animation == kRolling + 1; }) == 7);
    CHECK(p.step == 5 && p.vy == 0);
    play.step({Command::kJump});
    CHECK(play.until([&] { return p.animation == kJumping + 1; }) == 4 && p.vy == -9);
    // Any other key after it, and it doesn't.
    play.step({Command::kRoll, Command::kOther});
    CHECK(play.until([&] { return p.animation != kJumping + 1; }) == 11 && p.animation == kRunning + 1);
}

void testTurningAway(const std::filesystem::path &) {
    Play play(1);
    const Figure &p = play.p;
    play.step({Command::kUse});
    CHECK(p.animation == kTurningAway && p.x == 146);
    CHECK(play.until([&] { return p.animation == kStanding; }) == 10 && p.x == 150);
    // Not while walking.
    play.step({Command::kRight, Command::kUse});
    CHECK(p.animation == kWalking);
}

void testClimbing(const std::filesystem::path &) {
    Play play;
    const Game &game = play.game;
    const Figure &p = play.p;
    play.step({Command::kRight, Command::kRight});
    std::vector<std::pair<int, int>> way;
    std::vector<int> ways;
    for (int i = 0; i < 2000 && game.floor() < kRoof; ++i) {
        const bool arrived = play.step();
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
    CHECK(play.until([&] { return p.vx == 0; }) > 0 && p.x == 0);
    play.step({Command::kRight, Command::kRight});
    CHECK(play.until([&] { return game.floor() == 10; }) > 0 && p.storey == 3 && p.x == 340 && p.vx == -8);
    CHECK(play.until([&] { return p.storey == 2; }) > 0 && p.facing == 1 && p.x == -20);
    CHECK(play.until([&] { return p.storey == 1; }) > 0 && p.facing == -1 && p.x == 320);
    CHECK(play.until([&] { return game.floor() == 9; }) > 0 && p.storey == 3);
}

void testDoors(const std::filesystem::path &) {
    Play play(1);
    Game &game = play.game;
    Figure &p = play.p;
    // By a door, Up and Down take the stairs: the way up's by turns on the right and the left.
    p.x = 284;
    play.step({Command::kUp});
    CHECK(p.vx == 4 && p.animation == kWalking);
    play.step({Command::kDown, Command::kDown});
    CHECK(p.vx == -4);
    p.storey = 2;
    p.x = 4;
    play.step({Command::kDown, Command::kDown});
    CHECK(p.vx == 4);
    // Elsewhere, they jump and roll.
    p.x = 150;
    play.step({Command::kUp});
    CHECK(p.animation == kJumping);

    play.start(1);
    game.here().doors.shutRight[0] = true;
    play.step({Command::kRight, Command::kRight});
    CHECK(play.until([&] { return p.vx == 0; }) == 16 && p.x == 280 && p.animation == kStanding);
    play.step({Command::kJump});
    CHECK(p.x == 280 && p.animation == kStanding);
    game.here().doors.shutLeft[0] = true;
    play.step({Command::kRollLeft});
    CHECK(p.animation == kRolling + 1);
    p.x = 14;
    play.step();
    CHECK(p.x == 12 && p.animation == kStanding + 1);
}

void testJoystick(const std::filesystem::path &) {
    Play play(1);
    Game &game = play.game;
    const Figure &p = play.p;
    Stick &stick = play.host.joystick;
    const auto hold = [&](const Stick &held) {
        stick = held;
        play.step();
    };
    // The speed goes by how far it's held, at once, and back to none.
    hold({0.3f, 0});
    CHECK(p.vx == 0 && p.animation == kStanding);
    hold({0.5f, 0});
    CHECK(p.vx == 4 && p.animation == kWalking && p.x == 154);
    hold({1, 0});
    CHECK(p.vx == 8 && p.animation == kRunning);
    hold({-1, 0});
    CHECK(p.vx == -8 && p.facing == -1 && p.animation == kRunning + 1);
    hold({});
    CHECK(p.vx == 0 && p.animation == kStanding + 1);
    // Let go in a jump, it stops the player as they land.
    hold({1, 0});
    hold({1, 0, true});
    CHECK(p.animation == kJumping && p.vx == 8);
    hold({});
    CHECK(play.until([&] { return !p.is(kJumping); }) == 12 && p.vx == 8);
    play.step();
    CHECK(p.animation == kStanding && p.vx == 0);

    // In its middle it leaves the keys alone.
    play.step({Command::kLeft});
    for (int i = 0; i < 3; ++i)
        play.step();
    CHECK(p.vx == -4);

    // Down, the button rolls; held, one leap follows another.
    hold({0, 1, true});
    CHECK(p.animation == kRolling + 1 && p.vx == -4);
    stick = {0, 0, true};
    CHECK(play.until([&] { return p.is(kJumping); }) == 9 && p.step == 2 && p.vy == -9);
    stick = {0, 1, true};
    CHECK(play.until([&] { return p.is(kRolling); }) == 8 && p.step == 5);
    // Let go before that, nothing does.
    hold({});
    CHECK(play.until([&] { return !p.is(kRolling); }) > 0 && p.animation == kWalking + 1);

    // By a door, up and down take the stairs, whichever way it's held besides.
    play.start(1);
    game.player().x = 284;
    hold({-1, -1});
    CHECK(p.vx == 8);
    hold({0, 1});
    CHECK(p.vx == -8);
    game.player().storey = 2;
    game.player().x = 4;
    hold({0, 1});
    CHECK(p.vx == 8);
    game.player().x = 4;
    hold({0, -1});
    CHECK(p.vx == -8);

    // The other button is Enter, and both a Noid Avoider.
    play.start(1);
    hold({0, 0, false, true});
    CHECK(p.is(kTurningAway));
    hold({0, 0, true, true});
    CHECK(play.host.count("avoider") == 1 && game.status().avoiders == 4 && !p.is(kJumping));
}

void testCheats(const std::filesystem::path &) {
    Play play(1);
    const Status before = play.game.status();
    play.step({Command::kMoreKeys, Command::kMoreAvoiders, Command::kMorePizzas});
    const Status &status = play.game.status();
    CHECK(status.keys == before.keys + 1 && status.avoiders == before.avoiders + 1 && status.lives == before.lives + 1);
}

void testScore(const std::filesystem::path &) {
    Play play(1);
    Game &game = play.game;
    Figure &p = play.p;
    const auto climb = [&] {
        p.x = 338;
        p.storey = 3;
        p.vx = 8;
        p.facing = 1;
        return play.step();
    };
    // A floor higher than any before is worth 150, counted up to.
    CHECK(climb() && game.floor() == 2);
    std::vector<int> shown = {game.status().score};
    for (int i = 0; i < 11; ++i) {
        play.step();
        shown.push_back(game.status().score);
    }
    CHECK(shown == (std::vector<int>{62, 71, 80, 89, 98, 107, 116, 125, 134, 143, 150, 150}));
    p.x = -49;
    p.storey = 1;
    p.vx = -8;
    CHECK(play.step() && game.floor() == 1);
    CHECK(climb() && game.floor() == 2 && game.status().score == 150);
    play.start(kStreet);
    CHECK(game.status().score == 0 && game.floor() == kStreet);
}

void testPicture(const std::filesystem::path &) {
    Play play(1);
    Game &game = play.game;
    Figure &p = play.p;
    // The floor comes without the player, and they're there a frame later.
    CHECK(game.screen().at(100, 100) == 2 && game.screen().at(201, 161) == test::kNoidFurniture);
    CHECK(game.screen().at(160, 150) == 2);
    const auto drawn = [&] {
        play.step();
        return game.screen();
    };
    CHECK(drawn().at(160, 150) == test::kNoidPlayer);
    // The furniture is in front of the player, and so are the doors.
    p.x = 192;
    const Picture behind = drawn();
    CHECK(behind.at(195, 161) == test::kNoidPlayer && behind.at(201, 161) == test::kNoidFurniture);
    // Nobody is seen at the very sides, where the white marks are.
    p.x = 310;
    drawn();
    const Picture side = drawn();
    CHECK(side.at(303, 170) == 2 && side.at(311, 170) == test::kNoidPlayer && side.at(312, 170) == 2);
    CHECK(side.at(0, 145 + 1) == 15 && side.at(7, 145 + 2) == 15 && side.at(8, 145 + 1) == 2);
    CHECK(side.at(319, 145 + 1) == 15 && side.at(0, 145) == 2 && side.at(0, 145 + 3) == 2);
    // The way down from the storey in the middle is on the right.
    p.storey = 2;
    CHECK(drawn().at(0, 86 + 21) == 15);
    // On the street they're seen up to the left side, and there are no marks.
    play.start(kStreet);
    p.x = 0;
    const Picture street = drawn();
    CHECK(street.at(0, 150) == test::kNoidPlayer && street.at(319, 150) == 1);
}

// The CGA's game is the EGA's, on one screen where only what changes is drawn again.
void testCga(const std::filesystem::path &) {
    Play ega(1);
    Play cga(1, Card::kCga);
    const uint8_t player = cga.data.player[0].picture.pixels[0];
    const uint8_t floor = cga.data.picture(floorPictureFile(1))->pixels[0];
    CHECK(player != floor);
    for (int i = 0; ega.p.x < 296; ++i) { // from there on it goes by eights on the EGA
        const Command command = i % 20 == 10 ? Command::kJump : Command::kRight;
        ega.step({command});
        cga.step({command});
        CHECK(ega.p.x == cga.p.x && ega.p.y == cga.p.y && ega.game.random() == cga.game.random());
        // They're all there, and no trace of where they were, but for the
        // sides, where the EGA's marks are wider.
        Picture whole = ega.game.screen();
        toCga(whole);
        int wrong = 0;
        for (int y = 0; y < kScreenH; ++y)
            for (int x = 8; x < kScreenW - 8; ++x)
                wrong += whole.at(x, y) != cga.game.screen().at(x, y) ? 1 : 0;
        CHECK(wrong == 0);
    }
    // Its marks are four pixels wide.
    cga.start(1);
    cga.step();
    CHECK(cga.game.screen().at(0, 157) == 3 && cga.game.screen().at(3, 157) == 3);
    CHECK(cga.game.screen().at(4, 157) == floor && cga.game.screen().at(319, 157) == 3);
}

// What the Hercules is given after each frame is what the CGA shows.
void testHercules(const std::filesystem::path &) {
    Play cga(1, Card::kCga);
    Play hercules(1, Card::kHercules);
    Picture seen;
    hercules.host.onRefresh = [&] { seen = hercules.game.screen(); };
    const auto differing = [&](int fromRow, int toRow) {
        int wrong = 0;
        for (int y = fromRow; y < toRow; ++y)
            for (int x = 0; x < kScreenW; ++x)
                wrong += seen.at(x, y) != cga.game.screen().at(x, y) ? 1 : 0;
        return wrong;
    };
    const uint8_t player = cga.data.player[0].picture.pixels[0];
    for (int i = 0; i < 60; ++i) {
        const Command command = i % 20 == 10 ? Command::kJump : Command::kRight;
        cga.step({command});
        hercules.step({command});
        CHECK(cga.p.x == hercules.p.x && cga.game.random() == hercules.game.random() && differing(0, 180) == 0);
    }
    // The player has been erased from the game's own by then.
    CHECK(seen.at(hercules.p.x + 8, hercules.p.y + 8) == player);
    CHECK(hercules.game.screen().at(hercules.p.x + 8, hercules.p.y + 8) != player);
    // A box doesn't bring back the status bar that the floor began with.
    for (Play *play : {&cga, &hercules}) {
        play->step({Command::kHelp});
        play->step();
        play->step();
    }
    CHECK(hercules.host.count("box") == 1 && differing(180, kScreenH) == 0);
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
    // It comes without the score.
    drawStatusBar(screen, data, status);
    CHECK(screen.at(18, 190) == 0);
    drawScore(screen, data, status);
    const auto digitAt = [&](int x) { return screen.at(x, 190) - 1; };
    CHECK(digitAt(4) == -1 && digitAt(18) == 1 && digitAt(30) == 0 && digitAt(42) == 4 && digitAt(54) == 2);
    CHECK(digitAt(166) == 2 && digitAt(180) == 7 && digitAt(202) == 0 && digitAt(216) == 9);
    // Two pizzas, besides the one being taken up, and one Noid Avoider.
    CHECK(screen.at(76 + 15, 186) == 9 && screen.at(76 + 16, 186) == 0);
    CHECK(screen.at(116 + 7, 186) == 9 && screen.at(116 + 8, 189) == 0);
    status.score = 0;
    drawScore(screen, data, status);
    CHECK(digitAt(54) == 0);
}

} // namespace

static const test::Suite kSuite("noid.unit.game", {{"walking", testWalking},
                                                   {"leaping", testLeaping},
                                                   {"turning away", testTurningAway},
                                                   {"climbing", testClimbing},
                                                   {"doors", testDoors},
                                                   {"joystick", testJoystick},
                                                   {"cheats", testCheats},
                                                   {"score", testScore},
                                                   {"picture", testPicture},
                                                   {"CGA", testCga},
                                                   {"Hercules", testHercules},
                                                   {"status bar", testStatusBar}});
