// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: how the player moves through a level's tiles.
// Levels made here of the engine's own tiles; the player's numbers are
// game.ini's defaults (docs/engines/platformer/systems/physics.md).

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#include <algorithm>
#include <set>
#include <vector>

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

// The heights docs/engines/platformer/systems/making-a-game.md gives a tapped and a held jump for game.ini's jump,
// jump_hold and gravity, in units: the feet's highest above the floor.
void testJumpNumbers() {
    const struct {
        int jump;
        int hold;
        int gravity;
        int tapped;
        int held;
    } kJumps[] = {{56, 10, 4, 364, 924},
                  {56, 14, 4, 364, 1148},
                  {56, 6, 4, 364, 700},
                  {64, 10, 4, 480, 1120},
                  {48, 10, 4, 264, 744}};
    for (const auto &j : kJumps) {
        const auto peak = [&j](int held) {
            Play play(flatLevel());
            play.project.tuning.jump = j.jump;
            play.project.tuning.jumpHold = j.hold;
            play.project.tuning.gravity = j.gravity;
            play.run(1);
            int top = play.p().y;
            for (int i = 0; i < 120; ++i) {
                play.run(1, i < held ? press(&Controls::jump) : Controls{});
                top = std::min(top, play.p().y);
            }
            return kFloor - top;
        };
        CHECK(peak(1) == j.tapped);
        CHECK(peak(60) == j.held);
    }
}

// A block 4 tiles high from the level's left to column 10, the player standing on it.
Level blockLevel() {
    Level level = flatLevel();
    for (int x = 0; x < 10; ++x)
        for (int y = 8; y < 12; ++y)
            level.setTile(kFrontPlane, x, y, y == 8 ? tile::kGrass : tile::kDirt);
    level.objects[0].y = 7;
    return level;
}

// Walks right off the block, then presses jump on the `wait`th tick after: whether the player went up.
bool jumpsOffEdge(int wait, int coyote) {
    Play play(blockLevel());
    play.project.tuning.coyote = coyote;
    for (int i = 0; i < 200 && play.p().state == PlayerState::kGround; ++i)
        play.run(1, press(&Controls::right));
    CHECK(play.p().state == PlayerState::kAir && play.p().vy == 0);
    play.run(wait - 1, press(&Controls::right));
    play.run(1, both(&Controls::right, &Controls::jump));
    return play.p().vy < 0;
}

// Just off an edge, a jump still jumps, for `coyote` ticks; not after a jump, a drop through, the pogo stick, or
// placed in the air.
void testCoyote() {
    const int coyote = Tuning{}.coyote;
    CHECK(coyote > 0);
    for (int wait = 1; wait <= coyote; ++wait)
        CHECK(jumpsOffEdge(wait, coyote));
    CHECK(!jumpsOffEdge(coyote + 1, coyote));
    CHECK(jumpsOffEdge(3, 20));
    CHECK(!jumpsOffEdge(1, 0));

    // A second press just after a jump: the jump goes on, slowing.
    Play jumped(blockLevel());
    jumped.run(1);
    jumped.run(1, press(&Controls::jump));
    jumped.run(2);
    const int vy = jumped.p().vy;
    jumped.run(1, press(&Controls::jump));
    CHECK(jumped.p().vy > vy);

    // Dropped through a plank, or off the pogo stick in the air.
    Level planks = flatLevel();
    for (int x = 0; x < 10; ++x)
        planks.setTile(kFrontPlane, x, 8, tile::kPlank);
    planks.objects[0].y = 7;
    Play dropped(planks);
    dropped.run(1);
    dropped.run(1, press(&Controls::down));
    dropped.run(1, both(&Controls::down, &Controls::jump));
    CHECK(dropped.p().state == PlayerState::kAir);
    dropped.run(1);
    dropped.run(1, press(&Controls::jump));
    CHECK(dropped.p().vy > 0);

    Play pogo(blockLevel());
    pogo.run(1);
    pogo.run(1, press(&Controls::pogo));
    pogo.run(1);
    pogo.run(1, press(&Controls::pogo));
    CHECK(pogo.p().state == PlayerState::kAir);
    pogo.run(1);
    const int rising = pogo.p().vy;
    pogo.run(1, press(&Controls::jump));
    CHECK(pogo.p().vy > rising);

    // Started in the air, or back there after a life lost, with no floor stood on: no jump.
    Level high = flatLevel();
    high.objects[0].y = 3;
    Play placed(high);
    placed.run(2);
    CHECK(placed.p().state == PlayerState::kAir);
    placed.run(1, press(&Controls::jump));
    CHECK(placed.p().vy > 0);
    placed.world.respawn();
    placed.run(2);
    placed.run(1, press(&Controls::jump));
    CHECK(placed.p().vy > 0);
}

// The tick on which the player, tapping jump on the second, lands again.
int landingTick(const Level &level) {
    Play play(level);
    play.run(1);
    play.run(1, press(&Controls::jump));
    for (int i = 0; i < 200; ++i) {
        play.run(1);
        if (play.p().state == PlayerState::kGround)
            return int(play.world.ticks());
    }
    return 0;
}

// Jumps once from the floor, then presses jump `before` ticks ahead of landing (0: on the tick it lands), for
// `held` ticks: whether the player is going up again after.
bool jumpsOnLanding(int before, int held, int buffer) {
    const int landing = landingTick(flatLevel());
    CHECK(landing > 10);
    Play play(flatLevel());
    play.project.tuning.jumpBuffer = buffer;
    play.run(1);
    play.run(1, press(&Controls::jump));
    while (int(play.world.ticks()) < landing + 1) {
        const int now = int(play.world.ticks()) + 1;
        play.run(1, now >= landing - before && now < landing - before + held ? press(&Controls::jump) : Controls{});
    }
    return play.p().state == PlayerState::kAir && play.p().vy < 0;
}

// A jump pressed in the air up to `jump_buffer` ticks before landing jumps on landing, held or not; held from the
// last jump, it doesn't.
void testJumpBuffer() {
    const int buffer = Tuning{}.jumpBuffer;
    CHECK(buffer > 0);
    for (int before = 0; before < buffer; ++before) {
        CHECK(jumpsOnLanding(before, 1, buffer));
        CHECK(jumpsOnLanding(before, 100, buffer));
    }
    CHECK(!jumpsOnLanding(buffer, 1, buffer));
    CHECK(!jumpsOnLanding(1, 1, 0));
    CHECK(!jumpsOnLanding(0, 100, 0));

    // Held all along, one jump.
    Play held(flatLevel());
    held.run(1);
    held.world.takeSounds();
    held.run(200, press(&Controls::jump));
    CHECK(held.p().state == PlayerState::kGround && held.p().y == kFloor);
    const std::vector<Sfx> sounds = held.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kJump) == 1);

    // Down held as well, landing on a plank: down through it, to the floor, and no jump after.
    Level planks = flatLevel();
    for (int x = 0; x < 10; ++x)
        planks.setTile(kFrontPlane, x, 9, tile::kPlank);
    planks.objects[0].y = 8;
    const int landing = landingTick(planks);
    Play drop(planks);
    drop.run(1);
    drop.run(1, press(&Controls::jump));
    drop.run(landing - 5);
    drop.run(1, press(&Controls::down));
    bool through = false;
    for (int i = 0; i < 100; ++i) {
        drop.run(1, both(&Controls::down, &Controls::jump));
        through = through || drop.p().y > 9 * kTileUnits;
        CHECK(drop.p().vy >= 0);
    }
    CHECK(through);
    CHECK(drop.p().state == PlayerState::kGround && drop.p().y == kFloor);

    // On the pogo stick, jump only bounces higher.
    Play pogo(flatLevel());
    pogo.run(1);
    pogo.run(1, press(&Controls::pogo));
    int grounded = 0;
    for (int i = 0; i < 300; ++i) {
        pogo.run(1, i % 7 < 2 ? press(&Controls::jump) : Controls{});
        grounded += pogo.p().state != PlayerState::kPogo;
    }
    CHECK(grounded == 0);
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
    // Held at its top, up looks up.
    CHECK(play.p().look < 0);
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

// Held down for a while from a ledge, the view looks down and the player still hangs; tapped, they let go. Away
// from the wall lets go at once.
void testLookFromLedge() {
    Level level = flatLevel();
    for (int x = 8; x < 12; ++x)
        for (int y = 8; y < 12; ++y)
            level.setTile(kFrontPlane, x, y, tile::kStone);
    const auto hang = [&](Play &play) {
        play.run(60, press(&Controls::right));
        for (int i = 0; i < 80 && play.p().state != PlayerState::kHang; ++i)
            play.run(1, both(&Controls::right, &Controls::jump));
        CHECK(play.p().state == PlayerState::kHang);
        play.run(5);
    };
    Play look(level);
    hang(look);
    look.run(60, press(&Controls::down));
    CHECK(look.p().state == PlayerState::kHang);
    CHECK(look.p().look > 0);
    look.run(60);
    CHECK(look.p().state == PlayerState::kHang);
    CHECK(look.p().look == 0);
    look.run(3, press(&Controls::down));
    CHECK(look.p().state == PlayerState::kHang);
    look.run(1);
    CHECK(look.p().state == PlayerState::kAir);

    Play away(level);
    hang(away);
    away.run(1, press(&Controls::left));
    CHECK(away.p().state == PlayerState::kAir);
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

// A player playing, and the view of them moved on with each tick, as the game's is.
struct Viewed : Play {
    Camera camera;

    explicit Viewed(const Level &level) : Play(level) { camera.follow(world, kViewW, kViewH, true); }

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i) {
            world.tick(in);
            camera.follow(world, kViewW, kViewH, false);
        }
    }
    // Where the player's feet are in the view, in pixels.
    int feetX() const { return (p().x >> 4) - camera.x; }
    int feetY() const { return (p().y >> 4) - camera.y; }

    static constexpr int kViewW = 320;
    static constexpr int kViewH = 200;
};

// Across, the view shows more of where the player faces, eased round once they keep to it; turning to and fro, or
// standing, it stays still; the level's edges hold it.
void testViewAhead() {
    Level wide;
    wide.create(80, 16);
    for (int x = 0; x < wide.width; ++x)
        for (int y = 12; y < wide.height; ++y)
            wide.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    wide.objects.push_back({"start", 40, 11, 1, 1, {}});
    Viewed view(wide);
    // Facing right at the start, the player is left of the middle.
    CHECK(view.feetX() == Viewed::kViewW / 2 - 3 * kTileSize);
    view.run(200, press(&Controls::right));
    CHECK(Viewed::kViewW - view.feetX() == 11 * kTileSize);
    view.run(300, press(&Controls::left));
    CHECK(view.feetX() == 11 * kTileSize);
    std::set<int> xs;
    for (int i = 0; i < 200; ++i) {
        view.run(1);
        xs.insert(view.camera.x);
    }
    CHECK(xs.size() == 1);
    // Turning a tick at a time, each way in turn, quicker than the view goes round.
    Viewed turning(wide);
    xs.clear();
    for (int i = 0; i < 20; ++i) {
        turning.run(1, press(i % 2 ? &Controls::right : &Controls::left));
        turning.run(15);
        xs.insert(turning.camera.x);
    }
    CHECK(xs.size() == 1);
    CHECK(turning.camera.lead == 3 * kTileSize);

    // At the level's left edge, facing left, the view still starts at it.
    Viewed edge(flatLevel());
    edge.run(10, press(&Controls::left));
    edge.run(100);
    CHECK(edge.camera.x == 0);
    edge.run(400, press(&Controls::right));
    CHECK(edge.camera.x == 40 * kTileSize - Viewed::kViewW);
}

// Falling fast down a shaft, the view leads down, to show 4 tiles below the feet; landed, it settles back.
void testViewFalling() {
    Level deep;
    deep.create(20, 80);
    for (int x = 0; x < deep.width; ++x) {
        deep.setTile(kFrontPlane, x, 60, tile::kGrass);
        if (x < 6)
            deep.setTile(kFrontPlane, x, 10, tile::kGrass);
    }
    deep.objects.push_back({"start", 3, 9, 1, 1, {}});
    Viewed view(deep);
    view.run(10);
    const int standing = view.feetY();
    CHECK(standing == Viewed::kViewH * 3 / 5);
    for (int i = 0; i < 200 && view.p().state == PlayerState::kGround; ++i)
        view.run(1, press(&Controls::right));
    int lowest = 0;
    bool fast = false;
    for (int i = 0; i < 400 && view.p().state != PlayerState::kGround; ++i) {
        view.run(1);
        if (view.p().vy >= view.project.tuning.maxFall && view.p().y > 30 * kTileUnits) {
            fast = true;
            lowest = std::max(lowest, view.feetY());
        }
    }
    CHECK(fast);
    CHECK(lowest == Viewed::kViewH - 4 * kTileSize);
    CHECK(view.p().state == PlayerState::kGround);
    view.run(120);
    CHECK(view.feetY() == standing);
    CHECK(view.camera.fall == 0);
}

// game.ini's [view] moves the view as it says: further ahead and kept to the middle, settled higher, more shown
// below a fall, and looking down sooner and further.
void testViewNumbers() {
    // Tall enough that the level's edges don't stop the view up and down.
    Level wide;
    wide.create(80, 40);
    for (int x = 0; x < wide.width; ++x)
        for (int y = 30; y < wide.height; ++y)
            wide.setTile(kFrontPlane, x, y, y == 30 ? tile::kGrass : tile::kDirt);
    wide.objects.push_back({"start", 40, 29, 1, 1, {}});
    Viewed ahead(wide);
    ahead.project.view.lead = 96;
    ahead.project.view.zone = 0;
    ahead.project.view.standAt = 50;
    ahead.camera.follow(ahead.world, Viewed::kViewW, Viewed::kViewH, true);
    CHECK(ahead.feetX() == Viewed::kViewW / 2 - 96);
    ahead.run(200, press(&Controls::right));
    CHECK(ahead.feetX() == Viewed::kViewW / 2 - 96);
    ahead.run(60);
    CHECK(ahead.feetY() == Viewed::kViewH / 2);

    Viewed look(wide);
    look.project.view.lookAfter = 10;
    look.project.view.lookDown = 40;
    look.run(10);
    const int standing = look.feetY();
    look.run(9, press(&Controls::down));
    CHECK(look.p().look == 0);
    look.run(100, press(&Controls::down));
    CHECK(look.p().look == 40 && look.feetY() == standing - 40);

    Level deep;
    deep.create(20, 80);
    for (int x = 0; x < deep.width; ++x) {
        deep.setTile(kFrontPlane, x, 60, tile::kGrass);
        if (x < 6)
            deep.setTile(kFrontPlane, x, 10, tile::kGrass);
    }
    deep.objects.push_back({"start", 3, 9, 1, 1, {}});
    Viewed fall(deep);
    fall.project.view.fallShows = 6 * kTileSize;
    fall.run(10);
    for (int i = 0; i < 200 && fall.p().state == PlayerState::kGround; ++i)
        fall.run(1, press(&Controls::right));
    int lowest = 0;
    for (int i = 0; i < 400 && fall.p().state != PlayerState::kGround; ++i) {
        fall.run(1);
        if (fall.p().vy >= fall.project.tuning.maxFall && fall.p().y > 30 * kTileUnits)
            lowest = std::max(lowest, fall.feetY());
    }
    CHECK(lowest == Viewed::kViewH - 6 * kTileSize);
}

// Whatever [view]'s numbers in their ranges, the player stays in the view: led far ahead with a wide middle, turned
// back, falling with the most shown below, and looking up and down as far as they go.
void testViewKeepsPlayer() {
    Level level;
    level.create(80, 80);
    for (int x = 0; x < level.width; ++x) {
        level.setTile(kFrontPlane, x, 70, tile::kGrass);
        if (x < 40)
            level.setTile(kFrontPlane, x, 20, tile::kGrass);
    }
    level.objects.push_back({"start", 30, 19, 1, 1, {}});
    ViewTuning far;
    far.lead = 160;
    far.zone = 100;
    far.leadTurn = 240;
    far.fallShows = 200;
    far.lookUp = 200;
    far.lookDown = 200;
    ViewTuning narrow = far;
    narrow.zone = 0;
    narrow.top = 0;
    narrow.bottom = 0;
    for (const ViewTuning &tuning : {far, narrow}) {
        Viewed view(level);
        view.project.view = tuning;
        view.camera.follow(view.world, Viewed::kViewW, Viewed::kViewH, true);
        bool seen = true;
        const auto run = [&](int ticks, const Controls &in) {
            for (int i = 0; i < ticks; ++i) {
                view.run(1, in);
                const int half = kPlayerHalfWidth >> 4;
                seen = seen && view.feetX() - half >= 0 && view.feetX() + half <= Viewed::kViewW &&
                       view.feetY() - (kPlayerHeight >> 4) >= 0 && view.feetY() <= Viewed::kViewH;
            }
        };
        run(1, {});
        CHECK(seen);
        run(60, press(&Controls::left));
        run(100, press(&Controls::up));
        run(100, press(&Controls::down));
        run(200, press(&Controls::right));
        run(400, {});
        CHECK(view.p().y > 60 * kTileUnits);
        CHECK(seen);
    }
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

// A conveyor carries the player standing on it its way, walking or not, but not in the air.
void testConveyor() {
    Level level = flatLevel();
    for (int x = 2; x < 20; ++x)
        level.setTile(kFrontPlane, x, 12, tile::kConveyorRight);
    for (int x = 20; x < 38; ++x)
        level.setTile(kFrontPlane, x, 12, tile::kConveyorLeft);
    Play play(level);
    const Tuning &t = play.project.tuning;
    play.run(1);
    int x = play.p().x;
    play.run(10);
    CHECK(play.p().x == x + 10 * t.conveyor);
    x = play.p().x;
    play.run(10, press(&Controls::left));
    CHECK(play.p().x == x - 10 * (t.walk - t.conveyor));
    // Jumping, they're on their own.
    play.run(1, press(&Controls::jump));
    x = play.p().x;
    play.run(5);
    CHECK(play.p().state == PlayerState::kAir && play.p().x == x);
    // The other way past column 20.
    play.run(60);
    Player &p = play.world.player();
    p.x = 25 * kTileUnits;
    p.y = kFloor;
    p.state = PlayerState::kGround;
    play.run(10);
    CHECK(play.p().x == 25 * kTileUnits - 10 * t.conveyor);
}

// A spring throws the player up, landed or walked on, higher with jump held; on the pogo stick too.
void testSpring() {
    Level level = flatLevel();
    level.setTile(kFrontPlane, 6, 12, tile::kSpring);
    const auto rise = [&](bool held) {
        Play play(level);
        play.world.takeSounds();
        Player &p = play.world.player();
        p.x = 6 * kTileUnits + kTileUnits / 2;
        Controls in;
        in.jump = held;
        play.run(1, in);
        CHECK(play.p().state == PlayerState::kAir);
        const std::vector<Sfx> sounds = play.world.takeSounds();
        CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kSpring) == 1);
        CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kJump) == 0);
        int top = play.p().y;
        for (int i = 0; i < 120 && play.p().state == PlayerState::kAir; ++i) {
            play.run(1, in);
            top = std::min(top, play.p().y);
        }
        return kFloor - top;
    };
    const int low = rise(false);
    const int high = rise(true);
    CHECK(low > 5 * kTileUnits / 2);
    CHECK(high > low + 3 * kTileUnits);
    // Walked onto, it throws them the tick after.
    Play walk(level);
    for (int i = 0; i < 60 && walk.p().state == PlayerState::kGround; ++i)
        walk.run(1, press(&Controls::right));
    CHECK(walk.p().state == PlayerState::kAir && walk.p().x / kTileUnits == 6);

    Play pogo(level);
    Player &p = pogo.world.player();
    p.x = 6 * kTileUnits + kTileUnits / 2;
    p.y = kFloor - 2 * kUnit;
    p.vy = 40;
    p.state = PlayerState::kPogo;
    pogo.run(1);
    CHECK(pogo.p().state == PlayerState::kPogo && pogo.p().vy == -pogo.project.tuning.spring);
}

// In water the player walks and sinks slowly, a jump is a stroke up, and with the head out of it a whole jump.
void testWater() {
    Level level = flatLevel();
    for (int x = 10; x < 30; ++x)
        for (int y = 4; y < 12; ++y)
            level.setTile(kFrontPlane, x, y, y == 4 ? tile::kWater : tile::kWaterDeep);
    Play play(level);
    const Tuning &t = play.project.tuning;
    Player &p = play.world.player();
    p.x = 15 * kTileUnits;
    play.run(1);
    CHECK(play.p().water);
    int x = play.p().x;
    play.run(10, press(&Controls::right));
    CHECK(play.p().x == x + 10 * t.waterWalk);
    // A stroke, and sinking back no faster than water lets.
    play.world.takeSounds();
    play.run(1, press(&Controls::jump));
    CHECK(play.p().state == PlayerState::kAir && play.p().vy < 0 && play.p().vy >= -t.swim);
    std::vector<Sfx> sounds = play.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kSwim) == 1);
    int fastest = 0;
    for (int i = 0; i < 200 && play.p().state == PlayerState::kAir; ++i) {
        play.run(1);
        fastest = std::max(fastest, play.p().vy);
    }
    CHECK(play.p().state == PlayerState::kGround && fastest == t.waterFall);
    // Falling in fast: a splash, and slowed to it.
    p.y = 2 * kTileUnits;
    p.vy = t.maxFall;
    p.state = PlayerState::kAir;
    p.water = false;
    for (int i = 0; i < 20 && !play.p().water; ++i)
        play.run(1);
    sounds = play.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kSplash) == 1);
    play.run(10);
    CHECK(play.p().vy == t.waterFall);
    // The pogo stick doesn't bounce in it.
    p.state = PlayerState::kPogo;
    play.run(1);
    CHECK(play.p().state == PlayerState::kAir);
    // Nor does it start there: on the floor, or landing on it, pogo pressed is no bounce out.
    for (const bool landing : {false, true}) {
        Play pool(level);
        Player &q = pool.world.player();
        q.x = 15 * kTileUnits;
        pool.run(30);
        CHECK(pool.p().state == PlayerState::kGround && pool.p().y == kFloor);
        if (landing) {
            q.y = kFloor - t.waterFall;
            q.vy = t.waterFall;
            q.state = PlayerState::kAir;
        }
        pool.world.takeSounds();
        pool.run(1, press(&Controls::pogo));
        int top = pool.p().y;
        for (int i = 0; i < 120; ++i) {
            pool.run(1);
            top = std::min(top, pool.p().y);
            CHECK(pool.p().state != PlayerState::kPogo);
        }
        const std::vector<Sfx> heard = pool.world.takeSounds();
        CHECK(kFloor - top < kTileUnits && std::count(heard.begin(), heard.end(), Sfx::kPogo) == 0);
    }
    // At the top, the head out of it: a whole jump, out.
    p.y = 4 * kTileUnits + kPlayerHeight / 2 + kTileUnits / 4;
    p.vy = 0;
    p.state = PlayerState::kAir;
    play.run(1, press(&Controls::jump));
    CHECK(play.p().vy == -t.jump);
    play.run(30, press(&Controls::jump));
    CHECK(!play.p().water && play.p().y < 4 * kTileUnits);
}

// A breakable tile goes, in four pieces, when a shot meets it or the pogo stick lands on it; walked on, it stays.
void testBreakable() {
    Level wall = flatLevel();
    wall.setTile(kFrontPlane, 8, 11, tile::kCrackedBrick);
    wall.setTile(kFrontPlane, 8, 10, tile::kCrackedBrick);
    Play shot(wall);
    shot.run(1);
    shot.world.takeSounds();
    shot.run(1, press(&Controls::shoot));
    shot.run(20);
    CHECK(shot.world.level().tile(kFrontPlane, 8, 11) == 0);
    CHECK(shot.world.level().tile(kFrontPlane, 8, 10) == tile::kCrackedBrick);
    const std::vector<Sfx> sounds = shot.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kBreak) == 1);
    CHECK(std::count_if(shot.world.actors().begin(), shot.world.actors().end(), [](const Actor &a) {
              return a.alive && a.type == ActorType::kPiece && a.value == tile::kCrackedBrick;
          }) == 4);
    shot.run(60);
    CHECK(std::none_of(shot.world.actors().begin(), shot.world.actors().end(),
                       [](const Actor &a) { return a.alive && a.type == ActorType::kPiece; }));

    Level floor = flatLevel();
    floor.setTile(kFrontPlane, 3, 12, tile::kCrackedRock);
    Play walk(floor);
    walk.run(30);
    CHECK(walk.p().y == kFloor && walk.world.level().tile(kFrontPlane, 3, 12) == tile::kCrackedRock);
    walk.run(1, press(&Controls::pogo));
    walk.run(40);
    CHECK(walk.world.level().tile(kFrontPlane, 3, 12) == 0);
    walk.run(1, press(&Controls::pogo));
    walk.run(80);
    CHECK(walk.p().state == PlayerState::kGround && walk.p().y == kFloor + kTileUnits);

    // A breakable slope, landed on by the middle of the feet as it's stood on, breaks the same.
    TileSet tiles = builtinTiles();
    tiles.info[tile::kSlopeUp].kind = TileKind::kBreakable;
    Level slope = flatLevel();
    slope.setTile(kFrontPlane, 3, 12, tile::kSlopeUp);
    Play slopes(slope, tiles);
    slopes.run(30);
    CHECK(slopes.p().state == PlayerState::kGround && slopes.p().y > kFloor && slopes.p().y < kFloor + kTileUnits);
    CHECK(slopes.world.level().tile(kFrontPlane, 3, 12) == tile::kSlopeUp);
    slopes.world.takeSounds();
    slopes.run(1, press(&Controls::pogo));
    slopes.run(40);
    CHECK(slopes.world.level().tile(kFrontPlane, 3, 12) == 0);
    const std::vector<Sfx> broke = slopes.world.takeSounds();
    CHECK(std::count(broke.begin(), broke.end(), Sfx::kBreak) == 1);
    slopes.run(1, press(&Controls::pogo));
    slopes.run(80);
    CHECK(slopes.p().state == PlayerState::kGround && slopes.p().y == kFloor + kTileUnits);
    // One that isn't breakable is bounced on, and stays.
    Play plain(slope);
    plain.run(30);
    plain.run(1, press(&Controls::pogo));
    plain.run(120);
    CHECK(plain.world.level().tile(kFrontPlane, 3, 12) == tile::kSlopeUp);
    CHECK(plain.p().state == PlayerState::kPogo && plain.p().y < kFloor + kTileUnits);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.physics",
           {
               {"stands", [](const std::filesystem::path &) { testStands(); }},
               {"walks", [](const std::filesystem::path &) { testWalks(); }},
               {"jumps", [](const std::filesystem::path &) { testJumps(); }},
               {"jump numbers", [](const std::filesystem::path &) { testJumpNumbers(); }},
               {"coyote", [](const std::filesystem::path &) { testCoyote(); }},
               {"jump buffer", [](const std::filesystem::path &) { testJumpBuffer(); }},
               {"wall", [](const std::filesystem::path &) { testWall(); }},
               {"slopes", [](const std::filesystem::path &) { testSlopes(); }},
               {"ledges", [](const std::filesystem::path &) { testLedges(); }},
               {"drop platform", [](const std::filesystem::path &) { testDropPlatform(); }},
               {"pole", [](const std::filesystem::path &) { testPole(); }},
               {"ledge grab", [](const std::filesystem::path &) { testLedgeGrab(); }},
               {"look from ledge", [](const std::filesystem::path &) { testLookFromLedge(); }},
               {"pogo", [](const std::filesystem::path &) { testPogo(); }},
               {"hazard", [](const std::filesystem::path &) { testHazard(); }},
               {"solid hazard", [](const std::filesystem::path &) { testSolidHazard(); }},
               {"fall out", [](const std::filesystem::path &) { testFallOut(); }},
               {"conveyor", [](const std::filesystem::path &) { testConveyor(); }},
               {"spring", [](const std::filesystem::path &) { testSpring(); }},
               {"water", [](const std::filesystem::path &) { testWater(); }},
               {"breakable", [](const std::filesystem::path &) { testBreakable(); }},
               {"view ahead", [](const std::filesystem::path &) { testViewAhead(); }},
               {"view falling", [](const std::filesystem::path &) { testViewFalling(); }},
               {"view numbers", [](const std::filesystem::path &) { testViewNumbers(); }},
               {"view keeps the player", [](const std::filesystem::path &) { testViewKeepsPlayer(); }},
           });
