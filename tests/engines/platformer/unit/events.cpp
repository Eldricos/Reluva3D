// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the scripted events a game's game.ini's objects may give its levels, trigger areas,
// spawners, screen shakes, rising liquids, crushers and auto-scrolls; tick by tick, saved part way, with two players,
// the difficulties, God Mode and No-Clip, the view, Check and the editor; and a game without them as it was
// (docs/engines/platformer/systems/objects.md#scripted-events).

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

constexpr int kAllEvents = kExtraTrigger | kExtraSpawner | kExtraShake | kExtraFlood | kExtraCrusher | kExtraScroll;

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

// A level 60 x 16 with a grass floor whose top is row 12, the player's start at column 3, an exit at column 56, and
// a door of stone at column 40, d1, for what's tested to open.
Level flatLevel() {
    Level level;
    level.create(60, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 40, y, tile::kStone);
    level.objects.push_back(object("start", 3, 11));
    level.objects.push_back(object("exit", 56, 10, {}, 1, 2));
    level.objects.push_back(object("door", 40, 9, {{"id", "d1"}}, 1, 3));
    return level;
}

Project eventGame() {
    Project p;
    p.objects = kAllEvents;
    return p;
}

constexpr int kFloor = 12 * kTileUnits;

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level, const Project &p = eventGame(), int skill = kNormal, int players = 1,
                  const Carried &carried = Carried{})
        : project(p), world(level, "events.lvl", builtinTiles(), project, skill, carried, {}, {}, players) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    void walkTo(int tx, int most = 2000) {
        Controls in;
        in.right = world.player().x < tx * kTileUnits + kTileUnits / 2;
        in.left = !in.right;
        for (int i = 0; i < most && (in.right ? world.player().x < tx * kTileUnits + kTileUnits / 2
                                              : world.player().x > tx * kTileUnits + kTileUnits / 2);
             ++i)
            world.tick(in);
    }
    const Actor *of(int object) const {
        for (const Actor &a : world.actors())
            if (a.object == object)
                return &a;
        return nullptr;
    }
    int count(ActorType type, bool standing = true) const {
        return int(std::count_if(world.actors().begin(), world.actors().end(), [&](const Actor &a) {
            return a.alive && a.type == type && (!standing || a.state != kStunned);
        }));
    }
    bool doorShut() const { return world.level().tile(kFrontPlane, 40, 10) != 0; }
    bool dead() const { return world.player().state == PlayerState::kDead; }
};

int countOf(const std::vector<Sfx> &sounds, Sfx sfx) {
    return int(std::count(sounds.begin(), sounds.end(), sfx));
}

bool all(const std::string &) {
    return true;
}

std::vector<std::string> lines(const std::vector<Problem> &problems) {
    std::vector<std::string> out;
    for (const Problem &p : problems)
        out.push_back(p.text);
    return out;
}

bool has(const std::vector<std::string> &found, const std::string &part) {
    return std::any_of(found.begin(), found.end(),
                       [&](const std::string &line) { return line.find(part) != std::string::npos; });
}

// Two worlds saved and loaded part way play on the same, tick by tick.
void checkResumes(const Level &level, Play &play, int ticks, const Controls &in = {}) {
    Play again(level, play.project, play.world.skill(), play.world.players());
    CHECK(again.world.loadState(play.world.saveState()));
    for (int i = 0; i < ticks; ++i) {
        play.world.tick(in);
        again.world.tick(in);
    }
    CHECK(again.world.saveState() == play.world.saveState());
}

// game.ini's objects: each name read back as written, and each offers its object alone.
void testProject() {
    Project p;
    p.objects = kExtraTrigger | kExtraCrusher | kExtraScroll;
    const std::string written = writeProject(p);
    CHECK(written.find("\nobjects=trigger,crusher,scroll\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(written, back) && back == p);
    CHECK(!parseProject("[game]\nengine=platformer\nobjects=spawner shake flood\n", back) &&
          back.objects == (kExtraSpawner | kExtraShake | kExtraFlood));
    const Project none;
    for (const char *type : {"trigger", "spawner", "shake", "flood", "crusher", "scroll"})
        CHECK(!objectOffered(type, none) && objectOffered(type, eventGame()));
    CHECK(objectOffered("trigger", p) && !objectOffered("spawner", p) && objectOffered("scroll", p));
}

// A trigger works its target as a player comes into it: once only, or each time they come back in.
void testTrigger() {
    Level level = flatLevel();
    level.objects.push_back(object("trigger", 10, 9, {{"target", "d1"}}, 2, 3));
    Play play(level);
    play.walkTo(8);
    CHECK(play.doorShut());
    play.walkTo(11);
    play.run(1);
    CHECK(!play.doorShut() && !play.of(3)->on);

    // Each time: a bridge switched in and out by each coming in.
    Level each = flatLevel();
    for (int x = 20; x < 24; ++x)
        each.setTile(kFrontPlane, x, 8, tile::kStone);
    each.objects.push_back(object("bridge", 20, 8, {{"id", "b"}, {"on", "on"}}, 4, 1));
    each.objects.push_back(object("trigger", 10, 9, {{"target", "b"}, {"repeat", "each time"}}, 2, 3));
    Play twice(each);
    const auto bridged = [&] { return twice.world.level().tile(kFrontPlane, 21, 8) != 0; };
    twice.walkTo(11);
    twice.run(1);
    CHECK(!bridged());
    // Standing in it works nothing more.
    twice.run(30);
    CHECK(!bridged());
    twice.walkTo(16);
    twice.walkTo(11);
    twice.run(1);
    CHECK(bridged());
    // Two players: either coming in works it, and the second coming in while the first is there too.
    Play two(each, eventGame(), kNormal, 2);
    Controls right;
    right.right = true;
    for (int i = 0; i < 400 && two.world.player(1).x < 11 * kTileUnits; ++i)
        two.world.tick(Controls{}, right);
    two.run(1);
    CHECK(two.world.level().tile(kFrontPlane, 21, 8) == 0);
    // Left out at the difficulty, it isn't there.
    Level hard = flatLevel();
    hard.objects.push_back(object("trigger", 10, 9, {{"target", "d1"}, {"skill", "hard"}}, 2, 3));
    Play easy(hard, eventGame(), kNormal);
    easy.walkTo(11);
    easy.run(1);
    CHECK(easy.doorShut() && !easy.of(3));
}

// A spawner brings its type one after another, no more alive than it says; once all it brought are beaten it works
// its target. Saved with some in play, it plays on the same.
void testSpawner() {
    Level level = flatLevel();
    level.objects.push_back(object("spawner", 30, 11,
                                   {{"id", "s"},
                                    {"on", "on"},
                                    {"kind", "walker"},
                                    {"count", "3"},
                                    {"every", "30"},
                                    {"most", "2"},
                                    {"target", "d1"}}));
    Play play(level);
    play.run(1);
    CHECK(play.count(ActorType::kWalker) == 1 && play.of(3)->dx == 1);
    const Actor *first = nullptr;
    for (const Actor &a : play.world.actors())
        if (a.type == ActorType::kWalker)
            first = &a;
    CHECK(first->object == -1 && first->x == 30 * kTileUnits + kTileUnits / 2 && first->dir == -1);
    play.run(29);
    CHECK(play.count(ActorType::kWalker) == 1);
    play.run(1);
    CHECK(play.count(ActorType::kWalker) == 2);
    // Two alive, the most: the third waits.
    play.run(60);
    CHECK(play.count(ActorType::kWalker) == 2 && play.of(3)->dx == 2);
    checkResumes(level, play, 90);
    // Shot down, as each is stunned another comes, till three have; then the door opens once they're all beaten.
    Controls shoot;
    shoot.shoot = true;
    for (int i = 0; i < 600 && play.doorShut(); ++i) {
        play.world.tick(i % 20 == 0 ? shoot : Controls{});
        play.world.carried().ammo = 50;
    }
    CHECK(!play.doorShut() && play.of(3)->dx == 3 && play.count(ActorType::kWalker, false) == 3 &&
          play.count(ActorType::kWalker) == 0);

    // Off at first, a switch's work turns it on; away from a player, it waits.
    Level near = flatLevel();
    near.objects.push_back(object("spawner", 30, 11, {{"id", "s"}, {"kind", "hopper"}, {"near", "5"}}));
    near.objects.push_back(object("trigger", 10, 9, {{"target", "s"}}, 2, 3));
    Play waits(near);
    waits.run(60);
    CHECK(waits.count(ActorType::kHopper) == 0);
    waits.walkTo(12);
    waits.run(60);
    CHECK(waits.count(ActorType::kHopper) == 0 && waits.of(3)->on);
    waits.walkTo(25);
    waits.run(2);
    CHECK(waits.count(ActorType::kHopper) == 1);

    // A game's own type, as summoned: without what it carries.
    Project own = eventGame();
    EnemyType blob;
    blob.name = "blob";
    blob.shots = 2;
    blob.attached = "blob 0 0";
    own.enemies = {blob};
    Level game = flatLevel();
    game.objects.push_back(object("spawner", 30, 11, {{"on", "on"}, {"kind", "blob"}, {"count", "1"}}));
    Play blobs(game, own);
    blobs.run(2);
    CHECK(blobs.count(ActorType::kEnemy) == 1);
    // One of a type the game hasn't brings nothing.
    Level none = flatLevel();
    none.objects.push_back(object("spawner", 30, 11, {{"on", "on"}, {"kind", "nothing"}}));
    Play nothing(none);
    nothing.run(100);
    CHECK(nothing.world.actors().size() == Play(none).world.actors().size());
}

// A shake runs its ticks, easing off at its end; drawn, the view moves, the play doesn't.
void testShake() {
    Level level = flatLevel();
    level.objects.push_back(object("shake", 1, 1, {{"id", "q"}, {"ticks", "30"}, {"strength", "4"}}));
    level.objects.push_back(object("trigger", 10, 9, {{"target", "q"}}, 2, 3));
    Play play(level);
    Level calm = flatLevel();
    calm.objects.push_back(object("trigger", 10, 9, {}, 2, 3));
    Play still(calm);
    CHECK(play.world.shake() == 0);
    Controls right;
    right.right = true;
    int shook = -1;
    std::vector<int> strengths;
    for (int i = 0; i < 200; ++i) {
        play.world.tick(right);
        still.world.tick(right);
        if (play.world.shake() > 0 && shook < 0) {
            shook = i;
            CHECK(countOf(play.world.takeSounds(), Sfx::kRumble) == 1);
        }
        if (shook >= 0 && int(strengths.size()) < 32)
            strengths.push_back(play.world.shake());
        CHECK(play.world.player().x == still.world.player().x && play.world.player().y == still.world.player().y);
    }
    CHECK(shook > 0);
    Play part(level);
    part.walkTo(10);
    CHECK(part.world.shake() == 4);
    checkResumes(level, part, 40);
    CHECK(part.world.shake() == 0);
    CHECK(strengths[0] == 4 && strengths[22] == 4 && strengths[23] == 3 && strengths[28] == 1 && strengths[30] == 0);
    int dx = 0;
    int dy = 0;
    shakeOffset(play.world, dx, dy);
    CHECK(dx == 0 && dy == 0);
}

// Water rises at its speed from the area's bottom to its top and stops; worked again it falls back. The player in it
// swims, or drowns without swimming; lava under its top hurts as a hazard does. Saved part way, it rises on the same.
void testFlood() {
    Level level = flatLevel();
    level.objects.push_back(object("flood", 6, 6, {{"id", "w"}, {"on", "on"}, {"speed", "16"}}, 6, 6));
    level.objects[0] = object("start", 8, 11);
    Play play(level);
    const Actor *w = play.of(3);
    CHECK(w->homeY == kFloor && w->on);
    play.run(1);
    CHECK(w->homeY == kFloor - 16);
    play.run(15);
    CHECK(w->homeY == kFloor - kTileUnits);
    CHECK(play.world.liquidAt(8 * kTileUnits, kFloor - 1) == TileKind::kWater);
    CHECK(play.world.liquidAt(5 * kTileUnits, kFloor - 1) == TileKind::kNone);
    play.run(16 * 3 / 2);
    checkResumes(level, play, 20);
    CHECK(play.world.player().water);
    play.run(200);
    w = play.of(3);
    CHECK(w->homeY == 6 * kTileUnits && !w->on && w->dy == 1);

    // Without swimming, they drown as it reaches the middle of their body; God Mode keeps them.
    Carried dry;
    dry.abilities = kAbilityPogo | kAbilityShoot;
    Play drown(level, eventGame(), kNormal, 1, dry);
    for (int i = 0; i < 200 && !drown.dead(); ++i)
        drown.world.tick({});
    CHECK(drown.dead() && drown.of(3)->homeY <= kFloor - kPlayerHeight / 2);
    Play god(level, eventGame(), kNormal, 1, dry);
    god.world.setPowers({true, false});
    god.run(200);
    CHECK(!god.dead());

    // Lava, rising when a trigger works it, then lowered by another.
    Level lava = flatLevel();
    lava.objects[0] = object("start", 3, 11);
    lava.objects.push_back(object("flood", 6, 9, {{"id", "l"}, {"liquid", "lava"}, {"speed", "8"}}, 4, 3));
    lava.objects.push_back(object("trigger", 4, 9, {{"target", "l"}}, 1, 3));
    lava.objects.push_back(object("trigger", 2, 9, {{"target", "l"}}, 1, 3));
    Play hot(lava);
    hot.walkTo(4);
    hot.run(1);
    CHECK(hot.of(3)->on);
    hot.run(80);
    hot.walkTo(7, 60);
    CHECK(hot.dead());
    Play cool(lava);
    cool.walkTo(4);
    cool.run(40);
    cool.walkTo(2);
    cool.run(1);
    const int top = cool.of(3)->homeY;
    cool.run(4);
    CHECK(cool.of(3)->homeY > top && cool.of(3)->dy == 1);
    // With health, a hit, and a moment out of its reach.
    Project health = eventGame();
    health.health = 3;
    Play hurt(lava, health);
    hurt.walkTo(4);
    hurt.run(200);
    hurt.walkTo(7, 30);
    CHECK(!hurt.dead() && hurt.world.player().health == 2);
}

// A crusher waits, drops at its speed to the floor, waits and rises at its own, over and over; under it, the player
// is crushed; God Mode stops it at their head instead; stood on, it carries them; an enemy under it is beaten.
void testCrusher() {
    Level level = flatLevel();
    level.objects.push_back(object(
        "crusher", 10, 4, {{"id", "c"}, {"down", "64"}, {"up", "16"}, {"wait_top", "10"}, {"wait_bottom", "5"}}, 2, 2));
    Play play(level);
    const Actor *c = play.of(3);
    CHECK(c->y == 6 * kTileUnits && c->state == kCrusherUp);
    play.run(10);
    CHECK(c->state == kCrusherUp);
    play.run(1);
    CHECK(c->state == kCrusherDropping);
    play.run(1);
    CHECK(c->y == 6 * kTileUnits + 64);
    play.run(23);
    CHECK(c->y == kFloor && c->state == kCrusherDown);
    play.run(6);
    CHECK(c->state == kCrusherRising);
    play.run(1);
    CHECK(c->y == kFloor - 16);
    checkResumes(level, play, 200);

    // Walked into, its side is a wall.
    Level side = flatLevel();
    side.objects.push_back(
        object("crusher", 10, 4, {{"down", "64"}, {"wait_top", "0"}, {"wait_bottom", "6000"}}, 2, 2));
    Play wall(side);
    wall.run(40);
    wall.walkTo(14, 300);
    CHECK(wall.world.player().x <= 10 * kTileUnits - kPlayerHalfWidth);

    Level under = flatLevel();
    under.objects[0] = object("start", 10, 11);
    under.objects.push_back(object("crusher", 10, 4, {{"down", "64"}, {"wait_top", "10"}}, 2, 2));
    Play crushed(under);
    crushed.run(40);
    CHECK(crushed.dead());
    Play god(under);
    god.world.setPowers({true, false});
    god.run(60);
    CHECK(!god.dead() && god.of(3)->y == kFloor - kPlayerHeight);
    // No-Clip flies through it, and it through them.
    Play through(under);
    through.world.setPowers({false, true});
    through.run(60);
    CHECK(!through.dead() && through.of(3)->state != kCrusherDropping);

    // Stood on, it carries the player down and up.
    Level ride = flatLevel();
    ride.objects[0] = object("start", 10, 7);
    ride.objects.push_back(object("crusher", 10, 8, {{"down", "32"}, {"wait_top", "20"}}, 2, 2));
    Play rider(ride);
    rider.run(20);
    CHECK(rider.world.player().y == 8 * kTileUnits && rider.world.player().state == PlayerState::kGround);
    rider.run(30);
    CHECK(rider.world.player().y == rider.of(3)->y - 2 * kTileUnits && rider.of(3)->y == kFloor);
    CHECK(!rider.dead());

    // An enemy under it is crushed and counts as beaten, working its target.
    Level enemy = flatLevel();
    enemy.objects.push_back(object("crusher", 20, 4, {{"down", "64"}, {"wait_top", "0"}}, 2, 2));
    enemy.objects.push_back(object("guard", 20, 11, {}));
    enemy.objects.push_back(object("charger", 21, 11, {{"target", "d1"}, {"dir", "right"}}));
    Play beaten(enemy);
    beaten.run(40);
    CHECK(!beaten.of(4)->alive && !beaten.of(5)->alive && !beaten.doorShut());

    // On a platform, or another crusher, there's no room below: crushed there, not pushed through it. The crushers
    // stop short of the floor, where one pushed through would land and live.
    Level onPlatform = flatLevel();
    onPlatform.objects[0] = object("start", 10, 7);
    onPlatform.objects.push_back(object("platform", 9, 8, {{"on", "off"}}));
    onPlatform.objects.push_back(object("crusher", 10, 2, {{"down", "32"}, {"wait_top", "10"}, {"reach", "5"}}, 2, 2));
    Play stood(onPlatform);
    stood.run(5);
    CHECK(stood.world.player().platform >= 0);
    for (int i = 0; i < 80 && !stood.dead(); ++i)
        stood.world.tick({});
    CHECK(stood.dead() && stood.world.player().y <= 8 * kTileUnits);
    Level onCrusher = flatLevel();
    onCrusher.objects[0] = object("start", 10, 7);
    onCrusher.objects.push_back(object("crusher", 10, 8, {{"on", "off"}}, 2, 2));
    onCrusher.objects.push_back(object("crusher", 10, 1, {{"down", "32"}, {"wait_top", "10"}, {"reach", "6"}}, 2, 2));
    Play between(onCrusher);
    for (int i = 0; i < 80 && !between.dead(); ++i)
        between.world.tick({});
    CHECK(between.dead() && between.world.player().y <= 8 * kTileUnits);
    // An enemy on a platform likewise, the crusher wider than the platform so that it stays under it.
    Level enemyOn = flatLevel();
    enemyOn.objects.push_back(object("platform", 19, 8, {{"on", "off"}}));
    enemyOn.objects.push_back(object("walker", 20, 7));
    enemyOn.objects.push_back(object("crusher", 19, 2, {{"down", "32"}, {"wait_top", "10"}, {"reach", "5"}}, 3, 2));
    Play flat(enemyOn);
    flat.run(80);
    CHECK(!flat.of(4)->alive);

    // Hanging from a ledge under it, the player is pushed off, not left hanging to climb into it; one resting on the
    // ledge leaves no room to catch it.
    Level ledge = flatLevel();
    for (int x = 8; x < 12; ++x)
        for (int y = 8; y < 12; ++y)
            ledge.setTile(kFrontPlane, x, y, tile::kStone);
    Level resting = ledge;
    ledge.objects.push_back(
        object("crusher", 7, 2, {{"down", "64"}, {"wait_top", "200"}, {"wait_bottom", "100"}}, 2, 2));
    resting.objects.push_back(object("crusher", 8, 6, {{"on", "off"}}, 2, 2));
    Controls right;
    right.right = true;
    Controls leap = right;
    leap.jump = true;
    const auto hang = [&](Play &play) {
        play.run(60, right);
        for (int i = 0; i < 80 && play.world.player().state != PlayerState::kHang; ++i)
            play.run(1, leap);
        return play.world.player().state == PlayerState::kHang;
    };
    Play hung(ledge);
    CHECK(hang(hung));
    for (int i = 0; i < 200 && hung.of(3)->state != kCrusherDown; ++i)
        hung.run(1);
    CHECK(hung.world.player().state == PlayerState::kAir);
    Controls up;
    up.up = true;
    hung.run(1, up);
    hung.run(40);
    CHECK(!hung.dead() && hung.world.player().y == kFloor && hung.world.player().x < 8 * kTileUnits);
    Play full(resting);
    CHECK(!hang(full));

    // Once, it drops each time it's worked, and waits up after.
    Level once = flatLevel();
    once.objects.push_back(object("crusher", 20, 4, {{"id", "c"}, {"cycle", "once"}, {"down", "64"}}, 2, 2));
    once.objects.push_back(object("trigger", 10, 9, {{"target", "c"}, {"repeat", "each time"}}, 1, 3));
    Play one(once);
    one.run(100);
    CHECK(one.of(3)->state == kCrusherUp && one.of(3)->y == 6 * kTileUnits);
    one.walkTo(11);
    one.run(30);
    CHECK(one.of(3)->state == kCrusherDown);
    one.run(400);
    CHECK(one.of(3)->state == kCrusherUp && !one.of(3)->on && one.of(3)->y == 6 * kTileUnits);
}

// An auto-scroll on from the start moves its view at its speed to its area's end; the player behind is pushed on,
// one caught against a wall crushed; two players are both kept in it; the view goes with it.
void testScroll() {
    Level level = flatLevel();
    level.objects.push_back(object("scroll", 0, 0, {{"on", "on"}, {"speed", "16"}}, 60, 16));
    Play play(level);
    Box view;
    bool across = false;
    CHECK(play.world.scrollView(view, across) && across && view.left == 0 && view.right == kScrollViewW);
    play.run(1);
    CHECK(play.world.scrollView(view, across) && view.left == 16);
    // The player standing still is pushed on by its left edge.
    play.run(400);
    CHECK(play.world.scrollView(view, across) && view.left == 16 * 401);
    CHECK(play.world.player().x == view.left + kPlayerHalfWidth && !play.dead());
    checkResumes(level, play, 60);
    CHECK(play.world.scrollView(view, across) && view.left == 16 * 461);
    Camera camera;
    camera.follow(play.world, 320, 200, true);
    CHECK(camera.x * kUnit == view.left);
    // Wider, the same view in its middle.
    Camera wide;
    wide.follow(play.world, 356, 200, true);
    CHECK(wide.x * kUnit == view.left - 18 * kUnit);
    // At the area's end it stops, and lets go.
    play.run(1000);
    CHECK(!play.world.scrollView(view, across) && play.of(3)->state == kScrollDone);
    CHECK(play.of(3)->homeX == 60 * kTileUnits - kScrollViewW);

    // Against the door's stone, pushed on, the player is crushed; God Mode is left behind.
    Level wall = flatLevel();
    wall.objects[0] = object("start", 30, 11);
    wall.objects.push_back(object("scroll", 0, 0, {{"on", "on"}, {"speed", "64"}}, 60, 16));
    Play squeezed(wall);
    for (int i = 0; i < 600 && !squeezed.dead(); ++i)
        squeezed.world.tick({});
    CHECK(squeezed.dead() && squeezed.world.player().x == 40 * kTileUnits - kPlayerHalfWidth);
    Play god(wall);
    god.world.setPowers({true, false});
    god.run(600);
    CHECK(!god.dead() && god.world.player().x == 30 * kTileUnits + kTileUnits / 2);

    // Two players, both pushed along.
    Play two(level, eventGame(), kNormal, 2);
    two.run(300);
    CHECK(two.world.scrollView(view, across));
    for (int i = 0; i < 2; ++i)
        CHECK(two.world.player(i).x >= view.left + kPlayerHalfWidth);
    // The leading edge stops one running ahead.
    Level slow = flatLevel();
    slow.objects.push_back(object("scroll", 0, 0, {{"on", "on"}, {"speed", "1"}}, 60, 16));
    Play ahead(slow);
    Controls right;
    right.right = true;
    ahead.run(200, right);
    CHECK(ahead.world.scrollView(view, across) && ahead.world.player().x == view.right - kPlayerHalfWidth);

    // Back at a checkpoint, it goes again from there.
    Level back = flatLevel();
    back.objects.push_back(object("checkpoint", 6, 10));
    back.objects.push_back(object("scroll", 0, 0, {{"on", "on"}, {"speed", "16"}}, 60, 16));
    Play again(back);
    again.walkTo(6);
    again.run(600);
    again.world.respawn();
    CHECK(again.world.scrollView(view, across) && view.left == 0);
    CHECK(again.world.player().x == 6 * kTileUnits + kTileUnits / 2);

    // Stopped by a trigger, it stays stopped when the player is back at the checkpoint.
    Level stop = flatLevel();
    stop.objects.push_back(object("checkpoint", 6, 10));
    stop.objects.push_back(object("scroll", 0, 0, {{"id", "a"}, {"on", "on"}, {"speed", "4"}}, 60, 16));
    stop.objects.push_back(object("trigger", 9, 9, {{"target", "a"}}, 1, 3));
    Play stopped(stop);
    stopped.walkTo(10);
    stopped.run(5);
    CHECK(!stopped.of(4)->on);
    stopped.world.respawn();
    CHECK(stopped.world.scrollView(view, across));
    const int placed = view.left;
    stopped.run(30);
    CHECK(stopped.world.scrollView(view, across) && view.left == placed && !stopped.of(4)->on);

    // Going down, the top crushes one standing on a platform, rather than pushing them through it.
    Level tall;
    tall.create(60, 30);
    for (int x = 0; x < tall.width; ++x)
        tall.setTile(kFrontPlane, x, 28, tile::kGrass);
    tall.objects.push_back(object("start", 10, 9));
    tall.objects.push_back(object("platform", 9, 10, {{"on", "off"}}));
    tall.objects.push_back(object("scroll", 0, 0, {{"on", "on"}, {"dir", "down"}, {"speed", "32"}}, 60, 30));
    Play down(tall);
    down.run(5);
    CHECK(down.world.player().platform >= 0);
    for (int i = 0; i < 300 && !down.dead(); ++i)
        down.world.tick({});
    CHECK(down.dead() && down.world.player().y <= 10 * kTileUnits);

    // Worked by a trigger, it begins from where the player is.
    Level later = flatLevel();
    later.objects.push_back(object("scroll", 0, 0, {{"id", "a"}}, 60, 16));
    later.objects.push_back(object("trigger", 20, 9, {{"target", "a"}}, 1, 3));
    Play begun(later);
    CHECK(!begun.world.scrollView(view, across));
    begun.walkTo(21);
    begun.run(1);
    CHECK(begun.world.scrollView(view, across) && view.left > 0);
}

// Drawn in code: a crusher's steel and a liquid's colour over what's under it; with neither, the level as it was.
void testArt() {
    Level level = flatLevel();
    level.objects.push_back(object("crusher", 4, 2, {{"on", "off"}}, 2, 2));
    level.objects.push_back(object("flood", 10, 8, {{"liquid", "lava"}, {"start", "full"}}, 3, 4));
    level.objects.push_back(object("flood", 14, 8, {{"start", "full"}}, 3, 4));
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
    const Color steel = at(drawn.world, 4 * kTileSize + 9, 2 * kTileSize + 9);
    CHECK(steel.r == 85 && steel.g == 85 && steel.b == 100);
    const Color lava = at(drawn.world, 11 * kTileSize, 10 * kTileSize);
    const Color water = at(drawn.world, 15 * kTileSize, 10 * kTileSize);
    const Color sky = at(plain.world, 11 * kTileSize, 10 * kTileSize);
    CHECK(lava.r > 150 && lava.b < 60 && water.b > sky.b - 1 && (water.r != sky.r || water.g != sky.g));
}

// Without them in game.ini's objects, none is in the level, and it plays as it would without them.
void testWithout() {
    Level plain = flatLevel();
    Level with = flatLevel();
    with.objects.push_back(object("crusher", 10, 4, {}, 2, 2));
    with.objects.push_back(object("flood", 6, 6, {{"on", "on"}}, 6, 6));
    with.objects.push_back(object("scroll", 0, 0, {{"on", "on"}}, 60, 16));
    with.objects.push_back(object("spawner", 30, 11, {{"on", "on"}}));
    with.objects.push_back(object("trigger", 10, 9, {{"target", "d1"}}, 2, 3));
    with.objects.push_back(object("shake", 1, 1, {{"id", "q"}}));
    Play a(plain, Project{});
    Play b(with, Project{});
    CHECK(a.world.actors().size() == b.world.actors().size());
    Controls right;
    right.right = true;
    for (int i = 0; i < 400; ++i) {
        a.world.tick(right);
        b.world.tick(right);
        CHECK(a.world.player().x == b.world.player().x && a.world.player().y == b.world.player().y);
    }
    const std::vector<std::string> found =
        lines(checkGame(Project{}, {{"one.lvl", with}}, [](const std::string &) { return true; }));
    CHECK(has(found, "The Crusher at 10,4 is in a game whose game.ini's objects hasn't crusher"));
    CHECK(has(found, "The Trigger Area at 10,9 is in a game whose game.ini's objects hasn't trigger"));
}

// What Check says of events that would do nothing, or can't do what they're for.
void testCheck() {
    Level good = flatLevel();
    good.objects.push_back(object("trigger", 10, 9, {{"target", "c"}}, 2, 3));
    good.objects.push_back(object("crusher", 20, 4, {{"id", "c"}, {"cycle", "once"}}, 2, 2));
    good.objects.push_back(object("flood", 6, 6, {{"on", "on"}}, 6, 6));
    good.objects.push_back(object("scroll", 0, 0, {{"on", "on"}}, 60, 16));
    good.objects.push_back(object("spawner", 30, 11, {{"on", "on"}, {"target", "d1"}}));
    CHECK(lines(checkLevel(good, all)).empty());

    Level level = flatLevel();
    level.objects.push_back(object("trigger", 10, 9, {}, 2, 3));
    level.objects.push_back(object("crusher", 20, 10, {{"cycle", "once"}}, 2, 2));
    level.objects.push_back(object("crusher", 39, 9, {}, 2, 2));
    level.objects.push_back(object("flood", 6, 6, {}, 6, 6));
    level.objects.push_back(object("scroll", 0, 0, {{"on", "on"}}, 20, 16));
    level.objects.push_back(object("scroll", 0, 0, {}, 60, 16));
    level.objects.push_back(object("spawner", 30, 11, {{"count", "0"}, {"target", "d1"}}));
    level.objects.push_back(object("shake", 1, 1, {{"id", "q"}}));
    const std::vector<std::string> found = lines(checkLevel(level, all));
    CHECK(has(found, "The Trigger Area at 10,9 has no target"));
    CHECK(has(found, "The Crusher at 20,10 waits to be worked, and nothing works it, so it never drops"));
    CHECK(has(found, "The Crusher at 20,10 has tiles right under it"));
    CHECK(has(found, "The Crusher at 39,9 has front tiles in its area"));
    CHECK(has(found, "The Rising Liquid at 6,6 starts empty and still, and nothing works it"));
    CHECK(has(found, "The Auto-Scroll at 0,0's area is no longer than the view along its way"));
    CHECK(has(found, "The Auto-Scroll at 0,0 is off, and nothing works it, so it never starts"));
    CHECK(has(found, "The Spawner at 30,11 is off, and nothing works it, so it never brings any"));
    CHECK(has(found, "The Spawner at 30,11 has no end to what it brings"));
    CHECK(has(found, "The Screen Shake at 1,1 is worked by nothing, so it never shakes"));

    // What only the game knows: a spawner's type.
    Level odd = flatLevel();
    odd.objects.push_back(object("spawner", 30, 11, {{"on", "on"}, {"kind", "walkr"}}));
    const std::vector<std::string> game =
        lines(checkGame(eventGame(), {{"one.lvl", odd}}, [](const std::string &) { return true; }));
    CHECK(has(game, "The Spawner at 30,11 brings walkr, which is neither the engine's enemy nor one game.ini makes, "
                    "so it brings none (walker?)"));
    // A game's type that's never stunned is never beaten, as a guard isn't.
    Project tough = eventGame();
    EnemyType rock;
    rock.name = "rock";
    rock.shots = 0;
    tough.enemies = {rock};
    Level rocks = flatLevel();
    rocks.objects.push_back(object("spawner", 30, 11, {{"on", "on"}, {"kind", "rock"}, {"target", "d1"}}));
    const std::vector<std::string> never =
        lines(checkGame(tough, {{"one.lvl", rocks}}, [](const std::string &) { return true; }));
    CHECK(has(never, "The Spawner at 30,11 brings rock, which is never stunned (shots 0), so its target is never "
                     "worked"));
    rocks.objects.back().props.erase("target");
    CHECK(
        !has(lines(checkGame(tough, {{"one.lvl", rocks}}, [](const std::string &) { return true; })), "never stunned"));
}

// A switch, a plate or a timed switch works each event as a target; a plate let up sends a liquid back.
void testSwitched() {
    Level level = flatLevel();
    level.objects.push_back(object("flood", 6, 6, {{"id", "w"}, {"speed", "16"}}, 6, 6));
    level.objects.push_back(object("plate", 8, 11, {{"target", "w"}}));
    level.objects[0] = object("start", 3, 11);
    Play play(level);
    play.walkTo(8);
    play.run(10);
    CHECK(play.of(3)->on && play.of(3)->dy == -1);
    const int risen = play.of(3)->homeY;
    play.walkTo(3);
    play.run(30);
    CHECK(risen < kFloor - 32);
    // Let up as the player walks off, it went back down, and stopped.
    CHECK(play.of(3)->dy == -1 && !play.of(3)->on && play.of(3)->homeY == kFloor);
    const std::vector<std::string> found = lines(checkLevel(level, all));
    CHECK(!has(found, "which it can't switch"));
}

#if RELUVA_PLATFORMER_EDITOR
// The editor: the Game panel's Objects page turns crushers on; one placed takes its area and its properties, and is
// saved with the game's objects.
void testEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(!objectOffered("crusher", ed.project()));
    ed.setLayer(Editor::Layer::kObjects);
    CHECK(ed.step());
    e.sys.click(448, 10);
    CHECK(ed.step());
    e.sys.click(520, 178, MouseButton::kRight); // Settings: back from Player to Objects, the last
    CHECK(ed.step());
    e.sys.click(520, 187 + 7 * 11); // Crushers, the eighth
    CHECK(ed.step());
    CHECK(ed.project().objects == kExtraCrusher && objectOffered("crusher", ed.project()));
    const int c = ed.placeObject("crusher", 8, 5);
    CHECK(c >= 0);
    ed.setProp(c, "down", "80");
    const LevelObject &placed = e.level().objects[size_t(c)];
    CHECK(placed.prop("down") == "80" && placed.w == 2 && placed.h == 2 && placed.y == 4 && !placed.prop("id").empty());
    CHECK(ed.save());
    Project saved;
    CHECK(!loadProject(e.target.path, saved) && saved.objects == kExtraCrusher);
}
#endif

} // namespace

static const reluva::test::Suite kSuite("platformer.unit.events",
                                        {
                                            {"project", [](const std::filesystem::path &) { testProject(); }},
                                            {"trigger", [](const std::filesystem::path &) { testTrigger(); }},
                                            {"spawner", [](const std::filesystem::path &) { testSpawner(); }},
                                            {"shake", [](const std::filesystem::path &) { testShake(); }},
                                            {"flood", [](const std::filesystem::path &) { testFlood(); }},
                                            {"crusher", [](const std::filesystem::path &) { testCrusher(); }},
                                            {"scroll", [](const std::filesystem::path &) { testScroll(); }},
                                            {"switched", [](const std::filesystem::path &) { testSwitched(); }},
                                            {"art", [](const std::filesystem::path &) { testArt(); }},
                                            {"without", [](const std::filesystem::path &) { testWithout(); }},
                                            {"check", [](const std::filesystem::path &) { testCheck(); }},
#if RELUVA_PLATFORMER_EDITOR
                                            {"editor", [](const std::filesystem::path &tmp) { testEditor(tmp); }},
#endif
                                        });
