// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: how the player moves through a level's tiles.
// Levels made here of the engine's own tiles; the player's numbers are
// game.ini's defaults (docs/engines/platformer/systems/physics.md).

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::platformer;

namespace {

// A level 40 x 16 with a grass floor whose top is row 12, the player standing on it at column 3.
Level flatLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back({"start", 3, 11, 1, 1, {}});
    return level;
}

constexpr int kFloor = 12 * kTileUnits;

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level, const TileSet &tiles = builtinTiles())
        : world(level, "test.lvl", tiles, project, kNormal, Carried{}) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    const Player &p() const { return world.player(); }
};

Controls press(bool Controls::*key) {
    Controls in;
    in.*key = true;
    return in;
}

Controls both(bool Controls::*a, bool Controls::*b) {
    Controls in;
    in.*a = true;
    in.*b = true;
    return in;
}

void testStands() {
    Play play(flatLevel());
    play.run(5);
    CHECK(play.p().state == PlayerState::kGround);
    CHECK(play.p().y == kFloor);
    CHECK(play.p().x == 3 * kTileUnits + kTileUnits / 2);
}

void testWalks() {
    Play play(flatLevel());
    const int x = play.p().x;
    play.run(60, press(&Controls::right));
    CHECK(play.p().x == x + 60 * play.project.tuning.walk);
    CHECK(play.p().dir == 1);
    play.run(10, press(&Controls::left));
    CHECK(play.p().dir == -1);
    CHECK(play.p().y == kFloor);
}

// Held, a jump goes higher than tapped; either way it comes back down to the floor.
void testJumps() {
    const auto peak = [](int held) {
        Play play(flatLevel());
        play.run(1);
        int top = play.p().y;
        for (int i = 0; i < 120; ++i) {
            play.run(1, i < held ? press(&Controls::jump) : Controls{});
            top = std::min(top, play.p().y);
        }
        CHECK(play.p().state == PlayerState::kGround);
        CHECK(play.p().y == kFloor);
        return kFloor - top;
    };
    const int tapped = peak(1);
    const int held = peak(60);
    CHECK(tapped > 1 * kTileUnits);
    CHECK(tapped < 2 * kTileUnits);
    CHECK(held > 3 * kTileUnits);
    CHECK(held < 4 * kTileUnits);
}

void testWall() {
    Level level = flatLevel();
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 10, y, tile::kStone);
    Play play(level);
    play.run(200, press(&Controls::right));
    CHECK(play.p().x == 10 * kTileUnits - kPlayerHalfWidth);
    CHECK(play.p().y == kFloor);
}

// Up a slope and down the other side, the feet on it all the way.
void testSlopes() {
    Level level = flatLevel();
    // Up from column 8 to a top two tiles higher, flat for two, then down.
    level.setTile(kFrontPlane, 8, 11, tile::kSlopeUp);
    level.setTile(kFrontPlane, 9, 10, tile::kSlopeUp);
    level.setTile(kFrontPlane, 9, 11, tile::kDirt);
    for (int x = 10; x < 12; ++x)
        for (int y = 10; y < 12; ++y)
            level.setTile(kFrontPlane, x, y, y == 10 ? tile::kGrass : tile::kDirt);
    level.setTile(kFrontPlane, 12, 10, tile::kSlopeDown);
    level.setTile(kFrontPlane, 12, 11, tile::kDirt);
    level.setTile(kFrontPlane, 13, 11, tile::kSlopeDown);
    Play play(level);
    bool climbed = false;
    for (int i = 0; i < 200; ++i) {
        play.run(1, press(&Controls::right));
        const Player &p = play.p();
        CHECK(p.state == PlayerState::kGround);
        if (p.x >> 8 == 11)
            climbed = climbed || p.y == 10 * kTileUnits;
        // Half way up the first slope's tile, half its height.
        if (p.x == 8 * kTileUnits + 8 * kUnit)
            CHECK(p.y == 11 * kTileUnits + 7 * kUnit);
    }
    CHECK(climbed);
    CHECK(play.p().y == kFloor);
    CHECK(play.p().x > 14 * kTileUnits);
}

// A plank is jumped up through from below and stood on; down and jump drop back through it.
void testLedges() {
    Level level = flatLevel();
    for (int x = 2; x < 6; ++x)
        level.setTile(kFrontPlane, x, 10, tile::kPlank);
    Play play(level);
    play.run(1);
    play.run(40, press(&Controls::jump));
    play.run(40);
    CHECK(play.p().state == PlayerState::kGround);
    CHECK(play.p().y == 10 * kTileUnits);
    play.run(1, press(&Controls::down));
    play.run(1, both(&Controls::down, &Controls::jump));
    play.run(40);
    CHECK(play.p().y == kFloor);
}

// Down and jump drop through a platform, stopped or moving, even one going down faster than the player falls.
void testDropPlatform() {
    for (const char *dir : {"stop", "right", "up", "down"}) {
        Level level = flatLevel();
        level.objects[0].y = 7;
        level.objects.push_back({"platform", 2, 8, 1, 1, {{"dir", dir}, {"speed", "64"}}});
        Play play(level);
        play.run(5);
        CHECK(play.p().state == PlayerState::kGround && play.p().platform >= 0);
        play.run(1, press(&Controls::down));
        play.run(1, both(&Controls::down, &Controls::jump));
        bool caught = false;
        bool landed = false;
        for (int i = 0; i < 60 && !landed; ++i) {
            play.run(1);
            caught = caught || play.p().platform >= 0;
            landed = play.p().state == PlayerState::kGround && play.p().y == kFloor;
        }
        CHECK(!caught);
        CHECK(landed);
    }

    // From a platform less than the drop above the ground (a falling one sinking onto it, or one going down slowly),
    // onto the ground, not into it.
    for (const LevelObject &o : {LevelObject{"fallplat", 2, 11, 1, 1, {}},
                                 LevelObject{"platform", 2, 8, 1, 1, {{"dir", "down"}, {"speed", "4"}}}}) {
        Level level = flatLevel();
        level.objects[0].y = o.y - 1;
        level.objects.push_back(o);
        Play play(level);
        for (int i = 0; i < 400 && !(play.p().platform >= 0 && play.p().y > kFloor - 4 * kUnit); ++i)
            play.run(1);
        CHECK(play.p().platform >= 0 && play.p().y < kFloor);
        play.run(1, press(&Controls::down));
        play.run(1, both(&Controls::down, &Controls::jump));
        int lowest = play.p().y;
        for (int i = 0; i < 60; ++i) {
            play.run(1);
            lowest = std::max(lowest, play.p().y);
        }
        CHECK(lowest == kFloor);
        CHECK(play.p().state == PlayerState::kGround && play.p().y == kFloor);
    }

    // Dropped through a platform low over the ground, the player jumps back up onto it.
    Level low = flatLevel();
    low.objects[0].y = 10;
    low.objects.push_back({"platform", 2, 11, 1, 1, {{"dir", "stop"}}});
    Play play(low);
    play.run(5);
    CHECK(play.p().platform >= 0);
    play.run(1, press(&Controls::down));
    play.run(1, both(&Controls::down, &Controls::jump));
    play.run(40);
    CHECK(play.p().state == PlayerState::kGround && play.p().y == kFloor);
    play.run(30, press(&Controls::jump));
    play.run(60);
    CHECK(play.p().state == PlayerState::kGround && play.p().platform >= 0);
    CHECK(play.p().y == 11 * kTileUnits);
}

void testPole() {
    Level level = flatLevel();
    for (int y = 4; y < 12; ++y)
        level.setTile(kFrontPlane, 3, y, y == 4 ? tile::kPoleTop : tile::kPole);
    Play play(level);
    play.run(1);
    play.run(1, press(&Controls::up));
    CHECK(play.p().state == PlayerState::kPole);
    play.run(200, press(&Controls::up));
    CHECK(play.p().state == PlayerState::kPole);
    const int top = play.p().y;
    CHECK(top < 7 * kTileUnits);
    play.run(10);
    CHECK(play.p().y == top);
    play.run(200, press(&Controls::down));
    CHECK(play.p().state == PlayerState::kGround);
    CHECK(play.p().y == kFloor);
}

// A wall too high to jump onto: the player hangs from its edge, then climbs up.
void testLedgeGrab() {
    Level level = flatLevel();
    for (int x = 8; x < 12; ++x)
        for (int y = 8; y < 12; ++y)
            level.setTile(kFrontPlane, x, y, tile::kStone);
    Play play(level);
    play.run(60, press(&Controls::right));
    CHECK(play.p().x == 8 * kTileUnits - kPlayerHalfWidth);
    bool hung = false;
    for (int i = 0; i < 80 && !hung; ++i) {
        play.run(1, both(&Controls::right, &Controls::jump));
        hung = play.p().state == PlayerState::kHang;
    }
    CHECK(hung);
    play.run(1, press(&Controls::up));
    play.run(40);
    CHECK(play.p().state == PlayerState::kGround);
    CHECK(play.p().y == 8 * kTileUnits);
    CHECK(play.p().x > 8 * kTileUnits);
}

// The pogo stick bounces again on landing, and higher than a jump with jump held.
void testPogo() {
    Play play(flatLevel());
    play.run(1);
    play.run(1, press(&Controls::pogo));
    CHECK(play.p().state == PlayerState::kPogo);
    int top = play.p().y;
    for (int i = 0; i < 200; ++i) {
        play.run(1, press(&Controls::jump));
        top = std::min(top, play.p().y);
    }
    CHECK(play.p().state == PlayerState::kPogo);
    CHECK(kFloor - top > 4 * kTileUnits);
    play.run(1, press(&Controls::pogo));
    play.run(200);
    CHECK(play.p().state == PlayerState::kGround);
}

void testHazard() {
    Level level = flatLevel();
    level.setTile(kFrontPlane, 8, 11, tile::kSpikes);
    Play play(level);
    play.run(100, press(&Controls::right));
    CHECK(play.p().state == PlayerState::kDead);
    play.run(200);
    CHECK(play.world.outcome() == Outcome::kDied);
}

// A hazard that is also solid kills pressed against: stood on, walked into, bumped into from below.
void testSolidHazard() {
    TileSet tiles = builtinTiles();
    tiles.info[tile::kStone].kind = TileKind::kHazard;

    Level floor = flatLevel();
    for (int x = 8; x < 12; ++x)
        floor.setTile(kFrontPlane, x, 12, tile::kStone);
    Play stood(floor, tiles);
    stood.run(100, press(&Controls::right));
    CHECK(stood.p().state == PlayerState::kDead);
    CHECK(stood.p().x < 9 * kTileUnits);

    Level wall = flatLevel();
    for (int y = 9; y < 12; ++y)
        wall.setTile(kFrontPlane, 10, y, tile::kStone);
    Play walked(wall, tiles);
    walked.run(200, press(&Controls::right));
    CHECK(walked.p().state == PlayerState::kDead);

    Level ceiling = flatLevel();
    for (int x = 0; x < 8; ++x)
        ceiling.setTile(kFrontPlane, x, 9, tile::kStone);
    Play bumped(ceiling, tiles);
    bumped.run(1);
    CHECK(bumped.p().state == PlayerState::kGround);
    bumped.run(20, press(&Controls::jump));
    CHECK(bumped.p().state == PlayerState::kDead);

    // Bounced on with the pogo stick.
    Level wide = flatLevel();
    for (int x = 8; x < 30; ++x)
        wide.setTile(kFrontPlane, x, 12, tile::kStone);
    Play bounced(wide, tiles);
    bounced.run(1);
    bounced.run(1, press(&Controls::pogo));
    CHECK(bounced.p().state == PlayerState::kPogo);
    bounced.run(300, press(&Controls::right));
    CHECK(bounced.p().state == PlayerState::kDead);
    CHECK(bounced.p().x < 12 * kTileUnits);

    // Not touching it, the player is safe.
    Play near(wall, tiles);
    near.run(60, press(&Controls::right));
    CHECK(near.p().state == PlayerState::kGround);
}

void testFallOut() {
    Level level = flatLevel();
    for (int x = 8; x < 12; ++x)
        for (int y = 12; y < 16; ++y)
            level.setTile(kFrontPlane, x, y, 0);
    Play play(level);
    play.run(400, press(&Controls::right));
    CHECK(play.world.outcome() == Outcome::kDied);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.physics", {
                                          {"stands", [](const std::filesystem::path &) { testStands(); }},
                                          {"walks", [](const std::filesystem::path &) { testWalks(); }},
                                          {"jumps", [](const std::filesystem::path &) { testJumps(); }},
                                          {"wall", [](const std::filesystem::path &) { testWall(); }},
                                          {"slopes", [](const std::filesystem::path &) { testSlopes(); }},
                                          {"ledges", [](const std::filesystem::path &) { testLedges(); }},
                                          {"drop platform", [](const std::filesystem::path &) { testDropPlatform(); }},
                                          {"pole", [](const std::filesystem::path &) { testPole(); }},
                                          {"ledge grab", [](const std::filesystem::path &) { testLedgeGrab(); }},
                                          {"pogo", [](const std::filesystem::path &) { testPogo(); }},
                                          {"hazard", [](const std::filesystem::path &) { testHazard(); }},
                                          {"solid hazard", [](const std::filesystem::path &) { testSolidHazard(); }},
                                          {"fall out", [](const std::filesystem::path &) { testFallOut(); }},
                                      });
