// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: ladders and vines, clinging to walls, crates pushed and ropes swung on; tick by tick,
// saved part way, with two players, God Mode and No-Clip, Check and the editor; and a game without them as it was
// (docs/engines/platformer/systems/physics.md#ladders-and-vines).

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#if RELUVA_PLATFORMER_EDITOR
#include "engines/platformer/editor/editor.h"
#include "tests/engines/platformer/unit/editing.h"
#endif

#include <algorithm>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;
#if RELUVA_PLATFORMER_EDITOR
using reluva::platformer::editing::Editing;
#endif

namespace {

constexpr int kFloor = 12 * kTileUnits;

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}) {
    return {type, x, y, 1, 1, std::move(props)};
}

// A level 40 x 16 with a grass floor whose top is row 12, the player's start at column 3.
Level flatLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back(object("start", 3, 11));
    return level;
}

Project climbGame() {
    Project p;
    p.objects = kExtraCrate | kExtraRope | kExtraCrusher;
    return p;
}

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level, const Project &p = climbGame(), int players = 1)
        : project(p), world(level, "climb.lvl", builtinTiles(), project, kNormal, Carried{}, {}, {}, players) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    const Player &p(int which = 0) const { return world.player(which); }
    const Actor *of(int object) const {
        for (const Actor &a : world.actors())
            if (a.object == object)
                return &a;
        return nullptr;
    }
};

Controls keys(std::initializer_list<bool Controls::*> held) {
    Controls in;
    for (bool Controls::*key : held)
        in.*key = true;
    return in;
}

// Two worlds saved and loaded part way play on the same, tick by tick.
void checkResumes(const Level &level, Play &play, int ticks, const Controls &in = {}) {
    Play again(level, play.project, play.world.players());
    CHECK(again.world.loadState(play.world.saveState()));
    for (int i = 0; i < ticks; ++i) {
        play.world.tick(in);
        again.world.tick(in);
        CHECK(again.world.player().x == play.world.player().x && again.world.player().y == play.world.player().y);
    }
    CHECK(again.world.saveState() == play.world.saveState());
}

// tiles.ini's kinds and game.ini's numbers, read back as written; none written for a game that keeps the defaults.
void testFormats() {
    for (const char *name : {"ladder", "vine", "slick"}) {
        TileKind kind = TileKind::kNone;
        CHECK(parseTileKind(name, kind) && std::string(tileKindName(kind)) == name);
    }
    const std::string plain = writeProject(Project{});
    for (const char *key : {"ladder=", "wall_cling=", "cling_slide=", "wall_kick=", "push=", "rope_pump="})
        CHECK(plain.find(key) == std::string::npos);
    Project p;
    p.tuning.wallCling = 1;
    p.tuning.ladder = 24;
    p.tuning.wallKick = 40;
    p.objects = kExtraCrate | kExtraRope;
    const std::string written = writeProject(p);
    CHECK(written.find("\nwall_cling=1\n") != std::string::npos &&
          written.find("\nobjects=crate,rope\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(written, back) && back == p);
    CHECK(parseProject("[game]\nengine=platformer\n[player]\nwall_cling=2\n", back));
    for (const char *type : {"crate", "rope"})
        CHECK(!objectOffered(type, Project{}) && objectOffered(type, climbGame()));
}

// A ladder six tiles high from the floor: Up takes hold, climbs at `ladder`, and out of its top they stand on it,
// a floor from above; Down there takes hold again, and down to the floor they stand.
void testLadder() {
    Level level = flatLevel();
    for (int y = 6; y < 12; ++y)
        level.setTile(kFrontPlane, 3, y, tile::kLadder);
    Play play(level);
    play.run(1);
    play.run(1, keys({&Controls::up}));
    CHECK(play.p().state == PlayerState::kLadder && play.p().x == 3 * kTileUnits + kTileUnits / 2);
    const int y = play.p().y;
    play.run(1, keys({&Controls::up}));
    CHECK(play.p().y == y - play.project.tuning.ladder);
    play.run(200, keys({&Controls::up}));
    CHECK(play.p().state == PlayerState::kGround && play.p().y == 6 * kTileUnits);
    // Stood on, it holds: nothing falls through its top.
    play.run(30);
    CHECK(play.p().state == PlayerState::kGround && play.p().y == 6 * kTileUnits);
    play.run(20, keys({&Controls::down}));
    CHECK(play.p().state == PlayerState::kLadder);
    checkResumes(level, play, 40, keys({&Controls::down}));
    play.run(200, keys({&Controls::down}));
    CHECK(play.p().state == PlayerState::kGround && play.p().y == kFloor);

    // Jumped off, with half a held jump; stepped off sideways at once from one a tile wide.
    Play jump(level);
    jump.run(1);
    jump.run(30, keys({&Controls::up}));
    jump.run(1, keys({&Controls::jump}));
    CHECK(jump.p().state == PlayerState::kAir && jump.p().vy < 0);
    Play off(level);
    off.run(1);
    off.run(30, keys({&Controls::up}));
    off.run(1, keys({&Controls::right}));
    CHECK(off.p().state == PlayerState::kAir && off.p().vx == off.project.tuning.walk);

    // Two tiles wide, left and right climb along it.
    Level wide = level;
    for (int y = 6; y < 12; ++y)
        wide.setTile(kFrontPlane, 4, y, tile::kLadder);
    Play along(wide);
    along.run(1);
    along.run(30, keys({&Controls::up}));
    const int x = along.p().x;
    along.run(4, keys({&Controls::right}));
    CHECK(along.p().state == PlayerState::kLadder && along.p().x == x + 4 * along.project.tuning.ladder);

    // Shooting on it is any way, as on a pole.
    Play shoot(level);
    shoot.run(1);
    shoot.run(30, keys({&Controls::up}));
    shoot.run(1);
    shoot.run(1, keys({&Controls::down, &Controls::shoot}));
    CHECK(shoot.p().shootDir == 1);
    // Shot down from in its top tile, the shot goes on down it: the top is a floor from above alone.
    Play top(level);
    top.run(1);
    top.run(200, keys({&Controls::up}));
    top.run(6, keys({&Controls::down}));
    top.run(1);
    CHECK(top.p().state == PlayerState::kLadder && ((top.p().y - 1) >> 8) == 6);
    top.run(1, keys({&Controls::down, &Controls::shoot}));
    top.run(3);
    CHECK(std::any_of(top.world.actors().begin(), top.world.actors().end(),
                      [](const Actor &a) { return a.alive && a.type == ActorType::kShot && a.y > 7 * kTileUnits; }));
}

// An enemy walks over a ladder's top as a floor, and through the rest of it.
void testLadderEnemies() {
    Level level = flatLevel();
    for (int x = 10; x < 20; ++x)
        level.setTile(kFrontPlane, x, 8, tile::kPlank);
    level.setTile(kFrontPlane, 20, 8, tile::kLadder);
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kLadder);
    for (int x = 21; x < 24; ++x)
        level.setTile(kFrontPlane, x, 8, tile::kPlank);
    level.objects.push_back(object("walker", 15, 7, {{"dir", "right"}}));
    Play play(level);
    int lowest = 0;
    for (int i = 0; i < 200; ++i) {
        play.run(1);
        lowest = std::max(lowest, play.of(1)->y);
    }
    CHECK(lowest == 8 * kTileUnits);
}

// A vine hanging from a ceiling: held by the hands, climbed up to its top and no higher, and let go past its end.
void testVine() {
    Level level = flatLevel();
    for (int x = 0; x < level.width; ++x)
        level.setTile(kFrontPlane, x, 3, tile::kStone);
    for (int y = 4; y < 9; ++y)
        level.setTile(kFrontPlane, 3, y, y == 8 ? tile::kVineEnd : tile::kVine);
    Play play(level);
    play.run(1);
    // Out of reach from the floor; a jump with Up held takes hold.
    play.run(1, keys({&Controls::up}));
    CHECK(play.p().state == PlayerState::kGround);
    bool held = false;
    for (int i = 0; i < 40 && !held; ++i) {
        play.run(1, keys({&Controls::up, &Controls::jump}));
        held = play.p().state == PlayerState::kLadder;
    }
    CHECK(held);
    play.run(200, keys({&Controls::up}));
    CHECK(play.p().state == PlayerState::kLadder);
    // Up to the ceiling it hangs from, the head against it.
    CHECK(play.p().y - kPlayerHeight == 4 * kTileUnits);
    checkResumes(level, play, 20, keys({&Controls::down}));
    play.run(200, keys({&Controls::down}));
    CHECK(play.p().state != PlayerState::kLadder);
    play.run(100);
    CHECK(play.p().state == PlayerState::kGround && play.p().y == kFloor);
}

// A wall four tiles high at column 10, and a slick one at 20.
Level wallLevel() {
    Level level = flatLevel();
    for (int y = 2; y < 12; ++y) {
        level.setTile(kFrontPlane, 10, y, tile::kStone);
        level.setTile(kFrontPlane, 20, y, tile::kSlickWall);
    }
    return level;
}

Project clingGame() {
    Project p = climbGame();
    p.tuning.wallCling = 1;
    return p;
}

// Jumping at a wall, held towards it: clinging, sliding at cling_slide, and a jump off it away; none without
// wall_cling, nor on a slick wall.
void testCling() {
    const Level level = wallLevel();
    Play play(level, clingGame());
    play.run(60, keys({&Controls::right}));
    bool clung = false;
    for (int i = 0; i < 60 && !clung; ++i) {
        play.run(1, keys({&Controls::right, &Controls::jump}));
        clung = play.p().state == PlayerState::kCling;
    }
    CHECK(clung && play.p().x == 10 * kTileUnits - kPlayerHalfWidth);
    int y = play.p().y;
    play.run(1, keys({&Controls::right}));
    CHECK(play.p().state == PlayerState::kCling && play.p().y == y + play.project.tuning.clingSlide);
    checkResumes(level, play, 10, keys({&Controls::right}));
    y = play.p().y;
    play.run(1, keys({&Controls::right, &Controls::jump}));
    CHECK(play.p().state == PlayerState::kAir && play.p().vx == -play.project.tuning.wallKick && play.p().dir == -1);
    // Held towards the wall, the jump still takes them away a while.
    play.run(5, keys({&Controls::right, &Controls::jump}));
    CHECK(play.p().x < 10 * kTileUnits - kPlayerHalfWidth - 4 * play.project.tuning.wallKick);
    // Let go, they fall.
    Play drop(level, clingGame());
    drop.run(60, keys({&Controls::right}));
    for (int i = 0; i < 60 && drop.p().state != PlayerState::kCling; ++i)
        drop.run(1, keys({&Controls::right, &Controls::jump}));
    drop.run(1);
    CHECK(drop.p().state == PlayerState::kAir);

    const auto clings = [&](const Project &game, int to) {
        Play p(level, game);
        p.world.player().x = to * kTileUnits - 3 * kTileUnits;
        p.run(60, keys({&Controls::right}));
        for (int i = 0; i < 60; ++i) {
            p.run(1, keys({&Controls::right, &Controls::jump}));
            if (p.p().state == PlayerState::kCling)
                return true;
        }
        return false;
    };
    CHECK(!clings(climbGame(), 10));
    CHECK(!clings(clingGame(), 20));

    // Slid down into water, they let go: no wall is clung to in it.
    Level pool = level;
    for (int x = 4; x < 10; ++x)
        for (int y2 = 9; y2 < 12; ++y2)
            pool.setTile(kFrontPlane, x, y2, y2 == 9 ? tile::kWater : tile::kWaterDeep);
    pool.objects[0] = object("start", 9, 3);
    Play swim(pool, clingGame());
    swim.run(1);
    bool clinging = false;
    bool wet = false;
    for (int i = 0; i < 300; ++i) {
        swim.run(1, keys({&Controls::right}));
        clinging = clinging || swim.p().state == PlayerState::kCling;
        wet = wet || (swim.p().water && swim.p().state == PlayerState::kCling);
    }
    CHECK(clinging && !wet);
}

// With a crate at column 8: walked into, it's pushed at `push`, the player after it; a wall stops it, and a crate
// behind it; off an edge it falls and lands; stood on; on a floor plate it holds it down.
void testCrate() {
    Level level = flatLevel();
    level.objects.push_back(object("crate", 8, 11));
    Play play(level);
    play.run(5);
    const Actor &crate = *play.of(1);
    CHECK(crate.ground && crate.y == kFloor);
    play.run(60, keys({&Controls::right}));
    const int x = crate.x;
    CHECK(x > 8 * kTileUnits + kTileUnits / 2);
    play.run(1, keys({&Controls::right}));
    CHECK(crate.x == x + play.project.tuning.push && play.p().x + kPlayerHalfWidth == crate.x - crate.halfWidth);

    // A wall stops it, and the player.
    Level walled = level;
    walled.setTile(kFrontPlane, 12, 11, tile::kStone);
    Play stopped(walled);
    stopped.run(200, keys({&Controls::right}));
    CHECK(stopped.of(1)->x == 11 * kTileUnits + kTileUnits / 2);
    CHECK(stopped.p().x == 11 * kTileUnits - kPlayerHalfWidth);
    // Two in a row: one can't be pushed into the other.
    Level pair = level;
    pair.objects.push_back(object("crate", 9, 11));
    Play two(pair);
    two.run(100, keys({&Controls::right}));
    CHECK(two.of(1)->x == 8 * kTileUnits + kTileUnits / 2 && two.of(2)->x == 9 * kTileUnits + kTileUnits / 2);

    // Of two stacked, the lower is pushed, and the upper rides on it.
    Level stack = level;
    stack.objects.push_back(object("crate", 8, 10));
    Play stacked(stack);
    stacked.run(80, keys({&Controls::right}));
    CHECK(stacked.of(1)->x > 8 * kTileUnits + kTileUnits / 2 && stacked.of(2)->x == stacked.of(1)->x &&
          stacked.of(2)->y == 11 * kTileUnits);
    // A conveyor carries it, as it does what stands on it.
    Level belt = level;
    belt.setTile(kFrontPlane, 8, 12, tile::kConveyorRight);
    Play carried(belt);
    carried.run(2);
    CHECK(carried.of(1)->x == 8 * kTileUnits + kTileUnits / 2 + 2 * carried.project.tuning.conveyor);

    // Over a pit, it falls to its floor; saved as it falls, it falls on the same.
    Level pit = level;
    for (int x2 = 10; x2 < 13; ++x2)
        for (int y = 12; y < 14; ++y)
            pit.setTile(kFrontPlane, x2, y, 0);
    Play falls(pit);
    bool falling = false;
    for (int i = 0; i < 300 && !falling; ++i) {
        falls.run(1, keys({&Controls::right}));
        falling = !falls.of(1)->ground && falls.of(1)->vy > 0;
    }
    CHECK(falling);
    checkResumes(pit, falls, 60);
    CHECK(falls.of(1)->ground && falls.of(1)->y == 14 * kTileUnits);

    // Stood on: its top is a floor, not dropped through.
    Play top(level);
    top.world.player().x = 8 * kTileUnits + kTileUnits / 2;
    top.world.player().y = 9 * kTileUnits;
    top.world.player().state = PlayerState::kAir;
    top.run(60);
    CHECK(top.p().state == PlayerState::kGround && top.p().y == 11 * kTileUnits && top.p().platform >= 0);
    // Down and jump is only a jump from it, there being no dropping through it.
    top.run(1, keys({&Controls::down, &Controls::jump}));
    top.run(60);
    CHECK(top.p().state == PlayerState::kGround && top.p().y == 11 * kTileUnits);

    // On a floor plate, it holds the plate's target switched.
    Level plated = level;
    plated.objects.push_back(object("plate", 10, 11, {{"target", "b"}}));
    plated.objects.push_back(object("bridge", 30, 8, {{"id", "b"}}));
    bool pressed = false;
    Play press(plated);
    for (int i = 0; i < 300 && !pressed; ++i) {
        press.run(1, keys({&Controls::right}));
        pressed = press.of(2)->on && (press.p().x >> 8) < 10;
    }
    CHECK(pressed);
}

// A crate under a crusher is broken; an enemy walks into one and turns; a shot stops at it.
void testCrateSolid() {
    Level level = flatLevel();
    level.objects.push_back(object("crate", 20, 11));
    level.objects.push_back({"crusher", 20, 2, 1, 2, {{"wait_top", "0"}}});
    Play play(level);
    for (int i = 0; i < 200 && play.of(1)->alive; ++i)
        play.run(1);
    CHECK(!play.of(1)->alive);
    // With it gone, the crusher's floor is the ground.
    play.run(100);
    CHECK(play.of(2)->alive && play.of(2)->y <= kFloor);

    Level walk = flatLevel();
    walk.objects.push_back(object("crate", 20, 11));
    walk.objects.push_back(object("walker", 24, 11, {{"dir", "left"}}));
    Play turns(walk);
    int turnedAt = 0;
    for (int i = 0; i < 400 && turnedAt == 0; ++i) {
        turns.run(1);
        if (turns.of(2)->dir > 0)
            turnedAt = turns.of(2)->x;
    }
    CHECK(turnedAt == 21 * kTileUnits + turns.of(2)->halfWidth);

    // Resting on a player's head, a crusher coming down on it breaks it: the head is no room. It's never pushed into
    // the player, who is crushed after.
    Level head = flatLevel();
    head.objects[0] = object("start", 20, 11);
    head.objects.push_back(object("crate", 20, 9));
    head.objects.push_back({"crusher", 20, 2, 1, 2, {{"wait_top", "0"}}});
    Play onHead(head);
    bool into = false;
    for (int i = 0; i < 200 && onHead.p().state != PlayerState::kDead; ++i) {
        onHead.run(1);
        into = into || (onHead.of(1)->alive && onHead.of(1)->box().overlaps(onHead.p().box()));
    }
    CHECK(!into && !onHead.of(1)->alive && onHead.p().state == PlayerState::kDead);

    // On a crusher rising, a crate lifts what stands on it: a player under a low ceiling is crushed, never in it.
    Level lift = flatLevel();
    lift.setTile(kFrontPlane, 20, 6, tile::kStone);
    lift.objects.push_back(object("crate", 20, 7));
    lift.objects.push_back({"crusher", 20, 8, 1, 2, {{"wait_top", "30"}, {"wait_bottom", "120"}}});
    Play lifted(lift);
    while (lifted.of(2)->y < kFloor)
        lifted.run(1);
    lifted.world.player().x = 20 * kTileUnits + kTileUnits / 2;
    lifted.world.player().y = lifted.of(1)->y - lifted.of(1)->height - kUnit;
    lifted.world.player().state = PlayerState::kAir;
    into = false;
    for (int i = 0; i < 400 && lifted.p().state != PlayerState::kDead; ++i) {
        lifted.run(1);
        into = into || (lifted.of(1)->alive && lifted.of(1)->box().overlaps(lifted.p().box()));
    }
    CHECK(!into && lifted.p().state == PlayerState::kDead && lifted.of(1)->alive);
    // Two stacked on it are both lifted, where there's room.
    Level stack = flatLevel();
    stack.objects.push_back(object("crate", 20, 7));
    stack.objects.push_back(object("crate", 20, 6));
    stack.objects.push_back({"crusher", 20, 8, 1, 2, {{"wait_top", "30"}, {"wait_bottom", "30"}}});
    Play both(stack);
    while (both.of(3)->y < kFloor)
        both.run(1);
    while (both.of(3)->y > 10 * kTileUnits)
        both.run(1);
    both.run(5);
    CHECK(both.of(1)->alive && both.of(2)->alive && both.of(1)->y == 8 * kTileUnits && both.of(2)->y == 7 * kTileUnits);

    // No-Clip's player, whom nothing holds, holds up no crate falling, nor stops one a conveyor carries.
    Level fall = flatLevel();
    fall.objects.push_back(object("crate", 20, 4));
    fall.objects.push_back(object("crate", 24, 11));
    for (int x = 24; x < 40; ++x)
        fall.setTile(kFrontPlane, x, 12, tile::kConveyorRight);
    Play flying(fall);
    flying.world.setPowers({false, true});
    flying.world.player().x = 20 * kTileUnits + kTileUnits / 2;
    flying.world.player().y = 9 * kTileUnits;
    flying.run(120);
    CHECK(flying.of(1)->ground && flying.of(1)->y == kFloor && flying.p().y == 9 * kTileUnits);
    flying.world.player().x = flying.of(2)->x + 2 * kTileUnits;
    flying.world.player().y = kFloor;
    const int carriedFrom = flying.of(2)->x;
    flying.run(60);
    CHECK(flying.of(2)->x == carriedFrom + 60 * flying.project.tuning.conveyor);

    // A shot stops at it.
    Level shot = flatLevel();
    shot.objects.push_back(object("crate", 6, 11));
    shot.objects.push_back(object("walker", 9, 11, {{"dir", "left"}, {"shots", "1"}}));
    Play fired(shot);
    fired.run(1);
    fired.run(1, keys({&Controls::shoot}));
    fired.run(30);
    CHECK(fired.of(2)->state != kStunned);
}

// Both players push one crate together, each their push; two on one ladder climb apart.
void testTwoPlayers() {
    Level level = flatLevel();
    level.objects.push_back(object("crate", 8, 11));
    for (int y = 6; y < 12; ++y)
        level.setTile(kFrontPlane, 20, y, tile::kLadder);
    Play play(level, climbGame(), 2);
    for (int i = 0; i < 60; ++i)
        play.world.tick(keys({&Controls::right}), keys({&Controls::right}));
    const int x = play.of(1)->x;
    play.world.tick(keys({&Controls::right}), keys({&Controls::right}));
    CHECK(play.of(1)->x - x == 2 * play.project.tuning.push);
    Play climb(level, climbGame(), 2);
    climb.world.player(0).x = climb.world.player(1).x = 20 * kTileUnits + kTileUnits / 2;
    climb.run(1);
    climb.world.tick(keys({&Controls::up}), keys({&Controls::up}));
    CHECK(climb.p(0).state == PlayerState::kLadder && climb.p(1).state == PlayerState::kLadder);
    for (int i = 0; i < 20; ++i)
        climb.world.tick(keys({&Controls::up}), Controls{});
    CHECK(climb.p(0).y < climb.p(1).y);
    checkResumes(level, climb, 20, keys({&Controls::up}));
}

// A rope of 6 tiles hanging from a ceiling at row 3: Up takes hold; held right it swings right and back; a jump
// lets go with its speed. The same each time, and saved mid-swing it swings on the same.
void testRope() {
    Level level = flatLevel();
    for (int x = 0; x < level.width; ++x)
        level.setTile(kFrontPlane, x, 2, tile::kStone);
    level.objects.push_back(object("rope", 12, 3, {{"length", "6"}}));
    level.objects[0] = object("start", 12, 11);
    Play play(level);
    play.run(1);
    bool held = false;
    for (int i = 0; i < 40 && !held; ++i) {
        play.run(1, keys({&Controls::up, &Controls::jump}));
        held = play.p().state == PlayerState::kRope;
    }
    CHECK(held);
    const Actor &rope = *play.of(1);
    int most = 0;
    for (int i = 0; i < 240; ++i) {
        // Held the way it's swinging, as a child on a swing pushes.
        play.run(1, rope.speed >= 0 ? keys({&Controls::right}) : keys({&Controls::left}));
        most = std::max(most, std::abs(rope.value));
    }
    CHECK(most > kRopeTurn / 24);
    CHECK(play.p().state == PlayerState::kRope);
    checkResumes(level, play, 60, keys({&Controls::right}));
    // Let go at the bottom of a swing, they fly off across.
    while (std::abs(rope.value) > kRopeTurn / 64)
        play.run(1);
    const int speed = rope.speed;
    play.run(1, keys({&Controls::jump}));
    CHECK(play.p().state == PlayerState::kAir && play.p().hold == -1);
    CHECK(speed != 0 && (play.p().vx > 0) == (speed > 0) && play.p().vx != 0);
    // Left alone, the rope comes to rest.
    play.run(3000);
    CHECK(rope.value == 0 && rope.speed == 0);

    // A wall three tiles off stops the swing: whoever's on it is never in the wall.
    Level walled = level;
    for (int y = 3; y < 12; ++y)
        walled.setTile(kFrontPlane, 15, y, tile::kStone);
    Play stopped(walled);
    stopped.run(1);
    for (int i = 0; i < 40 && stopped.p().state != PlayerState::kRope; ++i)
        stopped.run(1, keys({&Controls::up, &Controls::jump}));
    CHECK(stopped.p().state == PlayerState::kRope);
    int nearest = 0;
    for (int i = 0; i < 600; ++i) {
        stopped.run(1, stopped.of(1)->speed >= 0 ? keys({&Controls::right}) : keys({&Controls::left}));
        CHECK(stopped.p().x + kPlayerHalfWidth <= 15 * kTileUnits);
        nearest = std::max(nearest, stopped.p().x + kPlayerHalfWidth);
    }
    CHECK(nearest > 14 * kTileUnits);

    // Let go of just over the floor, they land before the swing's speed has had its ticks: the rest don't steer the
    // next jump.
    Level low = flatLevel();
    for (int x = 0; x < low.width; ++x)
        low.setTile(kFrontPlane, x, 7, tile::kStone);
    low.objects.push_back(object("rope", 12, 8, {{"length", "3"}}));
    low.objects[0] = object("start", 12, 11);
    Play landed(low);
    landed.run(1);
    for (int i = 0; i < 40 && landed.p().state != PlayerState::kRope; ++i)
        landed.run(1, keys({&Controls::up, &Controls::jump}));
    landed.run(30, keys({&Controls::down}));
    CHECK(landed.p().state == PlayerState::kRope);
    landed.run(1);
    landed.run(1, keys({&Controls::jump}));
    for (int i = 0; i < 30 && landed.p().state != PlayerState::kGround; ++i)
        landed.run(1);
    CHECK(landed.p().state == PlayerState::kGround && landed.p().kick == 0);
    landed.run(1, keys({&Controls::jump, &Controls::left}));
    landed.run(1, keys({&Controls::jump, &Controls::left}));
    CHECK(landed.p().state == PlayerState::kAir && landed.p().dir == -1 && landed.p().vx < 0);
}

// No-Clip on a ladder, a wall or a rope flies from there; God Mode's player is crushed by nothing while clinging.
void testPowers() {
    Level level = flatLevel();
    for (int y = 6; y < 12; ++y)
        level.setTile(kFrontPlane, 3, y, tile::kLadder);
    Play play(level);
    play.run(1);
    play.run(10, keys({&Controls::up}));
    CHECK(play.p().state == PlayerState::kLadder);
    play.world.setPowers({false, true});
    play.run(1, keys({&Controls::up}));
    CHECK(play.p().state == PlayerState::kAir);
    play.world.setPowers({});
    play.run(1, keys({&Controls::up}));
    CHECK(play.p().state == PlayerState::kLadder || play.p().state == PlayerState::kAir);
}

// Check: a crate walled in at both sides, or in a wall; a rope hanging into a wall; those of a game without them.
void testCheck() {
    Level level = flatLevel();
    level.setTile(kFrontPlane, 7, 11, tile::kStone);
    level.setTile(kFrontPlane, 9, 11, tile::kStone);
    level.objects.push_back(object("crate", 8, 11));
    level.objects.push_back(object("crate", 9, 11));
    level.setTile(kFrontPlane, 20, 8, tile::kStone);
    level.objects.push_back(object("rope", 20, 4));
    std::vector<std::string> found;
    for (const Problem &p : roomProblems(level, builtinTiles()))
        found.push_back(p.text);
    const auto has = [&](const std::string &part) {
        return std::any_of(found.begin(), found.end(),
                           [&](const std::string &l) { return l.find(part) != std::string::npos; });
    };
    CHECK(has("The Crate at 8,11 has walls at both sides, so it can't be pushed"));
    CHECK(has("The Crate at 9,11 is in a solid tile, so it can't move"));
    CHECK(has("The Rope at 20,4 hangs into a wall at 20,8"));
    // Walled in only where it's placed, in the air, it falls to where it can be pushed: no problem.
    Level falls = flatLevel();
    for (int y = 3; y < 7; ++y) {
        falls.setTile(kFrontPlane, 29, y, tile::kStone);
        falls.setTile(kFrontPlane, 31, y, tile::kStone);
    }
    falls.objects.push_back(object("crate", 30, 5));
    CHECK(roomProblems(falls, builtinTiles()).empty());
    // Where it comes to rest between walls, it's stuck.
    falls.setTile(kFrontPlane, 29, 11, tile::kStone);
    falls.setTile(kFrontPlane, 31, 11, tile::kStone);
    CHECK(roomProblems(falls, builtinTiles()).size() == 1);
    std::vector<std::string> game;
    for (const Problem &p : checkGame(Project{}, {{"one.lvl", level}}, [](const std::string &) { return true; }))
        game.push_back(p.text);
    CHECK(std::any_of(game.begin(), game.end(), [](const std::string &l) {
        return l.find("The Crate at 8,11 is in a game whose game.ini's objects hasn't crate") != std::string::npos;
    }));
}

// Drawn: a crate's frame, a rope's line down from where it hangs, a ladder's tile.
void testArt() {
    Level level = flatLevel();
    level.objects.push_back(object("crate", 8, 11));
    level.objects.push_back(object("rope", 14, 2, {{"length", "4"}}));
    Play drawn(level);
    Play plain(flatLevel());
    const Art art;
    Camera camera;
    const auto at = [&](const World &world, int x, int y) {
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        drawWorld(s, world, art, camera);
        const uint8_t *p = s.row(y) + size_t(x) * 4;
        return Color{p[0], p[1], p[2]};
    };
    const Color crate = at(drawn.world, 8 * kTileSize + 3, 11 * kTileSize + 8);
    const Color sky = at(plain.world, 8 * kTileSize + 3, 11 * kTileSize + 8);
    CHECK(crate.r != sky.r || crate.g != sky.g || crate.b != sky.b);
    const Color rope = at(drawn.world, 14 * kTileSize + kTileSize / 2, 4 * kTileSize);
    CHECK(rope.r == 170 && rope.g == 85 && rope.b == 0);
    CHECK(builtinTiles().at(tile::kLadder).kind == TileKind::kLadder &&
          builtinTiles().at(tile::kVine).kind == TileKind::kVine &&
          builtinTiles().at(tile::kSlickWall).kind == TileKind::kSlick);
    for (const char *frame : {"player.ladder0", "player.ladder1", "player.cling", "crate"})
        CHECK(builtinSprites().find(frame) != nullptr);
}

// Without them: crates and ropes in a game whose objects hasn't them aren't there, and it plays as without them;
// a game with the defaults never clings.
void testWithout() {
    Level with = flatLevel();
    with.objects.push_back(object("crate", 8, 11));
    with.objects.push_back(object("rope", 14, 2));
    Play a(flatLevel(), Project{});
    Play b(with, Project{});
    CHECK(a.world.actors().size() == b.world.actors().size());
    for (int i = 0; i < 300; ++i) {
        a.world.tick(keys({&Controls::right}));
        b.world.tick(keys({&Controls::right}));
        CHECK(a.world.player().x == b.world.player().x && a.world.player().y == b.world.player().y);
    }
    CHECK(a.world.saveState() == b.world.saveState());
    CHECK(a.world.saveState()[4].find("kick") == std::string::npos);
}

#if RELUVA_PLATFORMER_EDITOR
// The editor: the Game panel's Objects page turns crates on, and then offers Crate Push; one placed is saved with the
// game's objects. The Tiles page's Wall Cling turns it on, and offers its numbers.
void testEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(!objectOffered("crate", ed.project()));
    ed.setLayer(Editor::Layer::kObjects);
    CHECK(ed.step());
    e.sys.click(448, 10);
    CHECK(ed.step());
    e.sys.click(520, 178, MouseButton::kRight); // Settings: back from Player to Objects, the last
    CHECK(ed.step());
    e.sys.click(520, 187 + 9 * 11); // Crates, the tenth
    CHECK(ed.step());
    CHECK(ed.project().objects == kExtraCrate && objectOffered("crate", ed.project()));
    const int c = ed.placeObject("crate", 8, 5);
    CHECK(c >= 0 && e.level().objects[size_t(c)].type == "crate");
    e.sys.click(520, 178); // Settings: on to Player
    CHECK(ed.step());
    e.sys.click(520, 178); // and Tiles
    CHECK(ed.step());
    e.sys.click(520, 187 + 9 * 11); // Wall Cling, after the tiles' six, the enemies' two and Ladder Speed
    CHECK(ed.step());
    CHECK(ed.project().tuning.wallCling == 1);
    CHECK(ed.save());
    Project saved;
    CHECK(!loadProject(e.target.path, saved) && saved.objects == kExtraCrate && saved.tuning.wallCling == 1);
}
#endif

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.climbing",
           {
               {"formats", [](const std::filesystem::path &) { testFormats(); }},
               {"ladder", [](const std::filesystem::path &) { testLadder(); }},
               {"ladder enemies", [](const std::filesystem::path &) { testLadderEnemies(); }},
               {"vine", [](const std::filesystem::path &) { testVine(); }},
               {"cling", [](const std::filesystem::path &) { testCling(); }},
               {"crate", [](const std::filesystem::path &) { testCrate(); }},
               {"crate solid", [](const std::filesystem::path &) { testCrateSolid(); }},
               {"two players", [](const std::filesystem::path &) { testTwoPlayers(); }},
               {"rope", [](const std::filesystem::path &) { testRope(); }},
               {"powers", [](const std::filesystem::path &) { testPowers(); }},
               {"check", [](const std::filesystem::path &) { testCheck(); }},
               {"art", [](const std::filesystem::path &) { testArt(); }},
               {"without", [](const std::filesystem::path &) { testWithout(); }},
#if RELUVA_PLATFORMER_EDITOR
               {"editor", [](const std::filesystem::path &tmp) { testEditor(tmp); }},
#endif
           });
