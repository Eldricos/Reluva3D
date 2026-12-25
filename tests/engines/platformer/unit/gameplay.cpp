// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: what a level's objects do as the player meets
// them (docs/engines/platformer/systems/objects.md). Each level is made
// here of the engine's own tiles, with the player on a grass floor.

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#include <algorithm>
#include <optional>

using namespace reluva;
using namespace reluva::platformer;

namespace {

// A level 40 x 16 with a grass floor whose top is row 12, the player's start at column 3.
Level flatLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back({"start", 3, 11, 1, 1, {}});
    return level;
}

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

struct Play {
    Project project;
    World world;

    explicit Play(const Level &level, int skill = kNormal, const std::set<std::string> &done = {},
                  const Project &p = Project{})
        : project(p), world(level, "test.lvl", builtinTiles(), project, skill, Carried{}, {}, done) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    // Pressed for a tick, then let go.
    void tap(bool Controls::*key) {
        Controls in;
        in.*key = true;
        world.tick(in);
        world.tick({});
    }
    const Player &p() const { return world.player(); }
    int count(ActorType type) const {
        return int(std::count_if(world.actors().begin(), world.actors().end(),
                                 [&](const Actor &a) { return a.alive && a.type == type; }));
    }
    const Actor *find(ActorType type) const {
        for (const Actor &a : world.actors())
            if (a.alive && a.type == type)
                return &a;
        return nullptr;
    }
};

Controls press(bool Controls::*key) {
    Controls in;
    in.*key = true;
    return in;
}

void testItems() {
    Level level = flatLevel();
    level.objects.push_back(object("points", 5, 11, {{"value", "500"}}));
    level.objects.push_back(object("drop", 6, 11));
    level.objects.push_back(object("ammo", 7, 11, {{"amount", "3"}}));
    level.objects.push_back(object("key", 8, 11, {{"color", "blue"}}));
    level.objects.push_back(object("life", 9, 11));
    level.objects.push_back(object("goal", 10, 11));
    Play play(level);
    const Carried start = play.world.carried();
    play.run(140, press(&Controls::right));
    const Carried &c = play.world.carried();
    CHECK(c.score == start.score + 500);
    CHECK(c.drops == start.drops + 1);
    CHECK(c.ammo == start.ammo + 3);
    CHECK(c.lives == start.lives + 1);
    CHECK(c.goals == start.goals + 1);
    CHECK(play.world.keys()[size_t(keyColor("blue"))] == 1);
    CHECK(play.count(ActorType::kItem) == 0);
    // A goal is kept as taken, so that it isn't there again.
    CHECK(play.world.taken().count("test.lvl#10,11") == 1);
}

// A life each time the score passes a multiple of extraLife, and for each dropsForLife drops.
void testExtraLives() {
    Project project;
    project.extraLife = 1000;
    project.dropsForLife = 2;
    Level level = flatLevel();
    level.objects.push_back(object("points", 5, 11, {{"value", "1000"}}));
    level.objects.push_back(object("drop", 7, 11));
    level.objects.push_back(object("drop", 8, 11));
    Play play(level, kNormal, {}, project);
    const int lives = play.world.carried().lives;
    play.run(100, press(&Controls::right));
    CHECK(play.world.carried().lives == lives + 2);
    CHECK(play.world.carried().drops == 0);
}

// One item worth many lives at once: each life counted, the sound played once.
void testManyLives() {
    Project project;
    project.extraLife = 100;
    Level level = flatLevel();
    level.objects.push_back(object("points", 5, 11, {{"value", "5000"}}));
    Play play(level, kNormal, {}, project);
    play.world.takeSounds();
    const int lives = play.world.carried().lives;
    play.run(40, press(&Controls::right));
    CHECK(play.world.carried().lives == lives + 50);
    const std::vector<Sfx> sounds = play.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kLife) == 1);
}

// A value a property can't have: a choice not among its own is its default, a number is brought into range.
void testBadValues() {
    Level level = flatLevel();
    level.objects.push_back(object("points", 5, 11, {{"value", "-1000"}}));
    level.objects.push_back(object("points", 6, 11, {{"value", "750"}}));
    Play play(level);
    play.run(40, press(&Controls::right));
    CHECK(play.world.carried().score == 200);

    Level other = flatLevel();
    other.objects.push_back(object("zapper", 20, 4, {{"on_ticks", "100000"}, {"delay", "-5"}}, 1, 4));
    other.objects.push_back(object("platform", 20, 2, {{"dir", "sideways"}, {"speed", "500"}}));
    other.objects.push_back(object("walker", 30, 11, {{"dir", "up"}, {"shots", "0"}}));
    Play bad(other);
    const Actor *zapper = bad.find(ActorType::kZapper);
    CHECK(zapper->value == 6000 && zapper->timer == 0);
    const Actor *platform = bad.find(ActorType::kPlatform);
    CHECK(platform->dx == 1 && platform->dy == 0 && platform->speed == 64);
    const Actor *walker = bad.find(ActorType::kWalker);
    CHECK(walker->dir == -1 && walker->health == 1);
}

// Only what's in the game at its difficulty is in the level.
void testSkill() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 20, 11, {{"skill", "hard"}}));
    level.objects.push_back(object("walker", 22, 11, {{"skill", "normal"}}));
    CHECK(Play(level, kEasy).count(ActorType::kWalker) == 0);
    CHECK(Play(level, kNormal).count(ActorType::kWalker) == 1);
    CHECK(Play(level, kHard).count(ActorType::kWalker) == 2);
}

// A door of brick in the way: the key of its colour opens it.
void testKeyDoor() {
    Level level = flatLevel();
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 8, y, tile::kDoorRed);
    level.objects.push_back(object("door", 8, 9, {{"color", "red"}}, 1, 3));
    Play locked(level);
    locked.run(80, press(&Controls::right));
    CHECK(locked.p().x < 8 * kTileUnits);
    level.objects.push_back(object("key", 5, 11, {{"color", "red"}}));
    Play open(level);
    open.run(80, press(&Controls::right));
    CHECK(open.p().x > 9 * kTileUnits);
    CHECK(open.world.level().tile(kFrontPlane, 8, 10) == 0);
    CHECK(open.world.keys()[0] == 0);
}

// A switch's bridge: off, a gap the player falls through; on, its tiles are back.
void testSwitchBridge() {
    Level level = flatLevel();
    for (int x = 10; x < 14; ++x)
        for (int y = 12; y < 16; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kBridge : 0);
    level.objects.push_back(object("bridge", 10, 12, {{"id", "b1"}}, 4, 1));
    level.objects.push_back(object("switch", 3, 11, {{"target", "b1"}}));
    Play play(level);
    CHECK(play.world.level().tile(kFrontPlane, 11, 12) == 0);
    play.tap(&Controls::up);
    CHECK(play.find(ActorType::kSwitch)->on);
    CHECK(play.world.level().tile(kFrontPlane, 11, 12) == tile::kBridge);
    play.run(120, press(&Controls::right));
    CHECK(play.p().state == PlayerState::kGround);
    CHECK(play.p().x > 14 * kTileUnits);
    // And off again: a gap.
    Play fall(level);
    fall.run(100, press(&Controls::right));
    CHECK(fall.p().y > 12 * kTileUnits);
}

// A platform carries who stands on it, and turns at an arrow.
void testPlatform() {
    Level level;
    level.create(40, 16);
    level.objects.push_back({"start", 3, 9, 1, 1, {}});
    level.objects.push_back(object("platform", 2, 10, {{"dir", "right"}, {"speed", "8"}}));
    level.objects.push_back(object("arrow", 10, 10, {{"dir", "left"}}));
    Play play(level);
    play.run(30);
    CHECK(play.p().state == PlayerState::kGround);
    CHECK(play.p().platform >= 0);
    const int x = play.p().x;
    play.run(60);
    CHECK(play.p().x > x + 400);
    const Actor *platform = play.find(ActorType::kPlatform);
    play.run(300);
    CHECK(platform->dx == -1 || platform->x < 11 * kTileUnits);
    CHECK(play.p().state == PlayerState::kGround);

    // Lifted to a ceiling, the player is left under it, and falls once the platform goes on through.
    Level lift = flatLevel();
    for (int x = 16; x < 26; ++x)
        for (int y = 3; y < 5; ++y)
            lift.setTile(kFrontPlane, x, y, tile::kStone);
    lift.objects[0] = {"start", 20, 9, 1, 1, {}};
    lift.objects.push_back(object("platform", 20, 10, {{"dir", "up"}, {"speed", "8"}}));
    Play lifted(lift);
    int inside = 0;
    bool fell = false;
    for (int i = 0; i < 600; ++i) {
        lifted.run(1);
        const Box box = lifted.p().box();
        inside += box.top < 5 * kTileUnits && box.bottom > 3 * kTileUnits;
        fell = fell || (lifted.p().state == PlayerState::kGround && lifted.p().y == 12 * kTileUnits);
    }
    CHECK(inside == 0);
    CHECK(fell);
    CHECK(lifted.p().state != PlayerState::kDead);
}

// A platform or a zapper can start off, for a switch to start.
void testStartsOff() {
    Level level = flatLevel();
    level.objects.push_back(object("switch", 3, 11, {{"target", "p1"}}));
    level.objects.push_back(object("platform", 10, 8, {{"id", "p1"}, {"dir", "right"}, {"on", "off"}}));
    Play play(level);
    const int x = play.find(ActorType::kPlatform)->x;
    play.run(30);
    CHECK(play.find(ActorType::kPlatform)->x == x);
    play.tap(&Controls::up);
    play.run(30);
    CHECK(play.find(ActorType::kPlatform)->x > x);

    Level zapped = flatLevel();
    zapped.objects.push_back(object("switch", 3, 11, {{"target", "z1"}}));
    zapped.objects.push_back(object("zapper", 6, 8, {{"id", "z1"}, {"on", "off"}, {"off_ticks", "0"}}, 1, 4));
    Play off(zapped);
    CHECK(!off.world.zapperLit(*off.find(ActorType::kZapper)));
    off.run(60, press(&Controls::right));
    CHECK(off.p().state != PlayerState::kDead);
    Play on(zapped);
    on.tap(&Controls::up);
    CHECK(on.world.zapperLit(*on.find(ActorType::kZapper)));
    on.run(60, press(&Controls::right));
    CHECK(on.p().state == PlayerState::kDead);
}

// A platform turns back at the level's edge on every side, all of it kept in the level.
void testPlatformEdges() {
    for (const char *dir : {"left", "right", "up", "down"}) {
        Level level;
        level.create(20, 12);
        for (int x = 0; x < 4; ++x)
            level.setTile(kFrontPlane, x, 11, tile::kGrass);
        level.objects.push_back({"start", 1, 10, 1, 1, {}});
        level.objects.push_back(object("platform", 9, 5, {{"dir", dir}, {"speed", "64"}}));
        Play play(level);
        int outside = 0;
        for (int i = 0; i < 300; ++i) {
            play.run(1);
            const Box box = play.find(ActorType::kPlatform)->box();
            outside += box.left < 0 || box.top < 0 || box.right > 20 * kTileUnits || box.bottom > 12 * kTileUnits;
        }
        CHECK(outside == 0);
        CHECK(play.world.outcome() == Outcome::kPlaying);
    }

    // Going up, it turns before it carries a rider's head out of the level's top.
    Level level;
    level.create(20, 12);
    level.objects.push_back({"start", 9, 8, 1, 1, {}});
    level.objects.push_back(object("platform", 8, 9, {{"dir", "up"}, {"speed", "16"}}));
    Play play(level);
    int head = play.p().y;
    bool ridden = true;
    for (int i = 0; i < 300; ++i) {
        play.run(1);
        head = std::min(head, play.p().y - kPlayerHeight);
        ridden = ridden && play.p().state == PlayerState::kGround && play.p().platform >= 0;
    }
    CHECK(ridden);
    CHECK(head >= 0);
    CHECK(head < kTileUnits);
}

// An enemy stands on a platform, and rides one that moves.
void testEnemyOnPlatform() {
    Level level = flatLevel();
    level.objects.push_back(object("platform", 20, 8, {{"dir", "stop"}}));
    level.objects.push_back(object("walker", 20, 5));
    Play still(level);
    still.run(120);
    const Actor *walker = still.find(ActorType::kWalker);
    const Actor *platform = still.find(ActorType::kPlatform);
    CHECK(walker->y == platform->y - platform->height);

    level.objects[1].props = {{"dir", "right"}, {"speed", "12"}};
    level.objects[2].y = 7;
    Play moving(level);
    moving.run(30);
    const int from = moving.find(ActorType::kWalker)->x;
    bool on = true;
    for (int i = 0; i < 200; ++i) {
        moving.run(1);
        const Actor *w = moving.find(ActorType::kWalker);
        const Actor *p = moving.find(ActorType::kPlatform);
        on = on && w->y == p->y - p->height && w->x > p->x - p->halfWidth && w->x < p->x + p->halfWidth;
    }
    CHECK(on);
    CHECK(moving.find(ActorType::kWalker)->x > from + 4 * kTileUnits);

    // Lifted to a ceiling, it stays under it, and falls once the platform goes on through.
    Level lift = flatLevel();
    for (int x = 16; x < 26; ++x)
        for (int y = 3; y < 5; ++y)
            lift.setTile(kFrontPlane, x, y, tile::kStone);
    lift.objects.push_back(object("platform", 20, 10, {{"dir", "up"}, {"speed", "8"}}));
    lift.objects.push_back(object("walker", 20, 9));
    Play lifted(lift);
    int inside = 0;
    bool fell = false;
    for (int i = 0; i < 600; ++i) {
        lifted.run(1);
        const Box box = lifted.find(ActorType::kWalker)->box();
        inside += box.top < 5 * kTileUnits && box.bottom > 3 * kTileUnits;
        fell = fell || lifted.find(ActorType::kWalker)->y == 12 * kTileUnits;
    }
    CHECK(inside == 0);
    CHECK(fell);
}

// A shot stuns a walker for good; walked into, an awake one kills.
void testEnemies() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 12, 11, {{"dir", "left"}}));
    Play shoot(level);
    shoot.tap(&Controls::shoot);
    const int ammo = shoot.world.carried().ammo;
    shoot.run(60);
    CHECK(shoot.find(ActorType::kWalker)->state == kStunned);
    CHECK(ammo == Carried{}.ammo - 1);
    shoot.run(200, press(&Controls::right));
    CHECK(shoot.p().state != PlayerState::kDead);

    Play walk(level);
    walk.run(400);
    CHECK(walk.p().state == PlayerState::kDead);
    walk.run(200);
    CHECK(walk.world.outcome() == Outcome::kDied);
}

// A charger takes two shots, a guard none.
void testToughEnemies() {
    Level level = flatLevel();
    level.objects.push_back(object("charger", 14, 11, {{"dir", "left"}}));
    Play play(level);
    play.tap(&Controls::shoot);
    play.run(40);
    CHECK(play.find(ActorType::kCharger)->state != kStunned);
    play.run(20);
    play.tap(&Controls::shoot);
    play.run(40);
    const Actor *charger = play.find(ActorType::kCharger);
    CHECK(charger && charger->state == kStunned);

    Level guarded = flatLevel();
    guarded.objects.push_back(object("guard", 14, 11, {{"dir", "left"}}));
    Play guard(guarded);
    for (int i = 0; i < 3; ++i) {
        guard.tap(&Controls::shoot);
        guard.run(20);
    }
    CHECK(guard.find(ActorType::kGuard)->state != kStunned);
}

// A hopper waits on the ground, then hops towards the player, each hop a height of its own; and it kills.
void testHopper() {
    constexpr int kFloor = 12 * kTileUnits;
    for (const bool playerLeft : {true, false}) {
        Level level = flatLevel();
        level.objects[0].x = playerLeft ? 3 : 36;
        level.objects.push_back(object("hopper", 20, 11, {{"dir", playerLeft ? "right" : "left"}}));
        Play play(level);
        const int from = play.find(ActorType::kHopper)->x;
        play.run(20);
        CHECK(play.find(ActorType::kHopper)->y == kFloor);
        std::set<int> heights;
        int top = kFloor;
        for (int i = 0; i < 300; ++i) {
            play.run(1);
            const Actor *hopper = play.find(ActorType::kHopper);
            top = std::min(top, hopper->y);
            if (hopper->ground && top < kFloor) {
                heights.insert(top);
                top = kFloor;
            }
        }
        const Actor *hopper = play.find(ActorType::kHopper);
        CHECK(playerLeft ? hopper->x < from - 4 * kTileUnits : hopper->x > from + 4 * kTileUnits);
        CHECK(hopper->dir == (playerLeft ? -1 : 1));
        CHECK(heights.size() >= 2);
        CHECK(play.p().state != PlayerState::kDead);
        for (int i = 0; i < 1200 && play.p().state != PlayerState::kDead; ++i)
            play.run(1);
        CHECK(play.p().state == PlayerState::kDead);
    }
}

// A flyer waves up and down along its way and turns at walls; within 10 tiles of the player, its middle height
// drifts towards the player's.
void testFlyer() {
    // Far from the player: each 90-tick wave at the same height.
    Level far = flatLevel();
    far.objects.push_back(object("flyer", 34, 6));
    Play wave(far);
    wave.run(10);
    const int y = wave.find(ActorType::kFlyer)->y;
    int top = y;
    int bottom = y;
    for (int i = 0; i < 90; ++i) {
        wave.run(1);
        top = std::min(top, wave.find(ActorType::kFlyer)->y);
        bottom = std::max(bottom, wave.find(ActorType::kFlyer)->y);
    }
    CHECK(wave.find(ActorType::kFlyer)->y == y);
    CHECK(bottom - top > 20 * kUnit);
    CHECK(wave.find(ActorType::kFlyer)->x < 34 * kTileUnits);

    // Near, above the player or below them on a shelf: a wave later, closer by 2 units a tick.
    for (const bool above : {true, false}) {
        Level near = flatLevel();
        if (!above) {
            for (int x = 0; x < 8; ++x)
                near.setTile(kFrontPlane, x, 5, tile::kStone);
            near.objects[0].y = 4;
        }
        near.objects.push_back(object("flyer", 6, above ? 4 : 10));
        Play drift(near);
        drift.run(10);
        const int before = drift.find(ActorType::kFlyer)->y;
        drift.run(90);
        CHECK(drift.find(ActorType::kFlyer)->y - before == (above ? 2 : -2) * 90);
    }

    // Between two walls, out of the player's reach: back and forth, from one to the other.
    Level walled = flatLevel();
    for (int y = 0; y < 12; ++y) {
        walled.setTile(kFrontPlane, 20, y, tile::kStone);
        walled.setTile(kFrontPlane, 30, y, tile::kStone);
    }
    walled.objects.push_back(object("flyer", 25, 5, {{"dir", "right"}}));
    Play turn(walled);
    int left = turn.find(ActorType::kFlyer)->x;
    int right = left;
    std::set<int> dirs;
    for (int i = 0; i < 600; ++i) {
        turn.run(1);
        const Actor *flyer = turn.find(ActorType::kFlyer);
        left = std::min(left, flyer->x);
        right = std::max(right, flyer->x);
        dirs.insert(flyer->dir);
    }
    const int half = turn.find(ActorType::kFlyer)->halfWidth;
    CHECK(left == 21 * kTileUnits + half);
    CHECK(right == 30 * kTileUnits - half);
    CHECK(dirs.size() == 2);
}

// A hanging dropper is harmless; a player coming below it within 2 tiles across, it drops, waits a second on the
// ground and climbs back.
void testDropper() {
    // Jumped up past one hanging in the open, the player's feet kept above it, from takeoffs a tick apart: touched,
    // and no one hurt. The player's box is taken a few pixels smaller all round, so as to count only a real touch.
    Level open = flatLevel();
    open.objects.push_back(object("dropper", 10, 9));
    int touched = 0;
    int hurt = 0;
    for (int wait = 0; wait < 40; ++wait) {
        Play play(open);
        for (int i = 0; i < 120; ++i) {
            Controls in = press(&Controls::right);
            in.jump = i >= wait;
            play.run(1, in);
            const Actor *dropper = play.find(ActorType::kDropper);
            if (dropper->state != kHanging)
                break;
            const Box body = play.p().box();
            const Box inner = {body.left + 3 * kUnit, body.top + 4 * kUnit, body.right - 3 * kUnit,
                               body.bottom - 2 * kUnit};
            touched += inner.overlaps(dropper->box());
            hurt += play.p().state == PlayerState::kDead;
        }
    }
    CHECK(touched > 0);
    CHECK(hurt == 0);

    // On the ground, coming towards it and going back once it drops.
    Level level = flatLevel();
    level.setTile(kFrontPlane, 20, 5, tile::kStone);
    level.objects.push_back(object("dropper", 20, 6));
    Play play(level);
    const Actor *dropper = play.find(ActorType::kDropper);
    const int home = dropper->y;
    CHECK(home == 6 * kTileUnits + dropper->height);
    play.run(60);
    CHECK(dropper->state == kHanging && dropper->y == home);
    for (int i = 0; i < 400 && dropper->state == kHanging; ++i)
        play.run(1, press(&Controls::right));
    CHECK(dropper->state == kDropping);
    CHECK(std::abs(play.p().x - dropper->x) < 2 * kTileUnits);
    CHECK(std::abs(play.p().x - dropper->x) > kTileUnits);
    for (int i = 0; i < 100 && dropper->state == kDropping; ++i)
        play.run(1, press(&Controls::left));
    CHECK(dropper->state == kLanded && dropper->y == 12 * kTileUnits);
    int waited = 0;
    for (; waited < 200 && dropper->state == kLanded; ++waited)
        play.run(1);
    CHECK(waited == kTicksPerSecond);
    CHECK(dropper->state == kRising);
    int climbed = 0;
    for (; climbed < 200 && dropper->state == kRising; ++climbed)
        play.run(1);
    CHECK(dropper->state == kHanging && dropper->y == home);
    CHECK(climbed == (12 * kTileUnits - home) / kUnit);
    CHECK(play.p().state != PlayerState::kDead);

    // Landed on a platform, it rides it, or falls off it; it never waits in the air.
    Level carried = flatLevel();
    carried.objects[0].x = 20;
    carried.setTile(kFrontPlane, 20, 5, tile::kStone);
    carried.objects.push_back(object("dropper", 20, 6));
    carried.objects.push_back(object("platform", 19, 9, {{"dir", "right"}, {"speed", "16"}}));
    Play ride(carried);
    const Actor *d = ride.find(ActorType::kDropper);
    int landed = 0;
    int unheld = 0;
    for (int i = 0; i < 200; ++i) {
        const int was = d->y;
        ride.run(1);
        if (d->state != kLanded)
            continue;
        ++landed;
        int platform = -1;
        unheld += d->y == was && ride.world.floorBetween(d->x, d->halfWidth, d->y, d->y, &platform) < 0;
    }
    CHECK(landed > 0);
    CHECK(unheld == 0);
}

// A falling platform sinks a pixel a tick under the player, carrying them, and once left rises half a pixel a tick
// back to where it was.
void testFallingPlatform() {
    Level level = flatLevel();
    level.objects[0] = {"start", 20, 7, 1, 1, {}};
    level.objects.push_back(object("fallplat", 19, 8));
    Play play(level);
    const Actor *platform = play.find(ActorType::kFallPlatform);
    const int home = platform->y;
    play.run(2);
    CHECK(play.p().state == PlayerState::kGround && play.p().platform >= 0);
    const int sunk = platform->y;
    play.run(40);
    CHECK(platform->y == sunk + 40 * kUnit);
    CHECK(play.p().state == PlayerState::kGround && play.p().y == platform->y - platform->height);
    // Off its end, down to the floor.
    play.run(30, press(&Controls::right));
    CHECK(play.p().state == PlayerState::kGround && play.p().y == 12 * kTileUnits);
    const int low = platform->y;
    CHECK(low > home);
    play.run(10);
    CHECK(platform->y == low - 10 * kUnit / 2);
    play.run((low - home) * 2 / kUnit);
    CHECK(platform->y == home);
    play.run(60);
    CHECK(platform->y == home);

    // Sunk to the ground under the player, it stops there, and the player stays still on it.
    Level grounded = flatLevel();
    grounded.objects[0] = {"start", 20, 10, 1, 1, {}};
    grounded.objects.push_back(object("fallplat", 19, 11));
    Play rest(grounded);
    const Actor *resting = rest.find(ActorType::kFallPlatform);
    rest.run(60);
    CHECK(resting->y - resting->height == 12 * kTileUnits);
    int moves = 0;
    for (int i = 0; i < 200; ++i) {
        rest.run(1);
        moves += rest.p().y != 12 * kTileUnits || resting->y - resting->height != 12 * kTileUnits;
    }
    CHECK(moves == 0);
    CHECK(rest.p().state == PlayerState::kGround);
}

// A holder takes a key gem of its colour, once, touched, and works its target; without one, nothing.
void testHolder() {
    Level level = flatLevel();
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 12, y, tile::kStone);
    level.objects.push_back(object("door", 12, 9, {{"id", "d1"}}, 1, 3));
    level.objects.push_back(object("holder", 8, 11, {{"color", "blue"}, {"target", "d1"}}));
    Play none(level);
    none.run(80, press(&Controls::right));
    CHECK(none.p().x < 12 * kTileUnits);
    CHECK(!none.find(ActorType::kHolder)->on);
    CHECK(none.world.level().tile(kFrontPlane, 12, 10) == tile::kStone);

    // A gem of another colour is kept; one of its own is taken, and the door opens.
    level.objects.push_back(object("key", 5, 11, {{"color", "red"}}));
    level.objects.push_back(object("key", 6, 11, {{"color", "blue"}}));
    level.objects.push_back(object("key", 7, 11, {{"color", "blue"}}));
    Play gem(level);
    gem.run(120, press(&Controls::right));
    CHECK(gem.find(ActorType::kHolder)->on);
    CHECK(gem.world.keys()[size_t(keyColor("red"))] == 1);
    CHECK(gem.world.keys()[size_t(keyColor("blue"))] == 1);
    CHECK(gem.world.level().tile(kFrontPlane, 12, 10) == 0);
    CHECK(gem.p().x > 13 * kTileUnits);
}

// A shooter's darts come along the floor at the player.
void testShooter() {
    Level level = flatLevel();
    level.objects.push_back(object("shooter", 15, 11, {{"dir", "left"}, {"interval", "30"}}));
    Play play(level);
    play.run(40);
    CHECK(play.count(ActorType::kDart) >= 1);
    play.run(200);
    CHECK(play.p().state == PlayerState::kDead);
}

// A zapper kills while lit and lets the player by while it isn't.
void testZapper() {
    Level level = flatLevel();
    level.objects.push_back(object("zapper", 6, 8, {{"on_ticks", "1000"}, {"off_ticks", "10"}}, 1, 4));
    Play lit(level);
    lit.run(60, press(&Controls::right));
    CHECK(lit.p().state == PlayerState::kDead);

    level.objects.back().props = {{"on_ticks", "10"}, {"off_ticks", "1000"}, {"delay", "0"}};
    Play dark(level);
    dark.run(15);
    dark.run(60, press(&Controls::right));
    CHECK(dark.p().state != PlayerState::kDead);
}

// Back at the checkpoint after a fall into spikes; the world is as it was.
void testCheckpoint() {
    Level level = flatLevel();
    level.objects.push_back(object("checkpoint", 6, 10));
    for (int x = 12; x < 14; ++x)
        level.setTile(kFrontPlane, x, 11, tile::kSpikes);
    Play play(level);
    play.run(40, press(&Controls::right));
    CHECK(play.world.takeCheckpoint());
    CHECK(!play.world.takeCheckpoint());
    play.run(200, press(&Controls::right));
    CHECK(play.p().state == PlayerState::kDead);
    play.run(200);
    CHECK(play.world.outcome() == Outcome::kDied);
    play.world.respawn();
    CHECK(play.world.outcome() == Outcome::kPlaying);
    CHECK(play.p().x == 6 * kTileUnits + kTileUnits / 2);
}

// The world as the front end copies it at a checkpoint, and puts back after a life lost.
struct Checkpointed {
    std::optional<World> saved;
    int dying = 0; // copies of a world in which the player is dying
};

// Waits, then walks right until dead or `ticks` have gone, keeping the world when a checkpoint is touched.
Checkpointed walkToCheckpoint(Play &play, int wait, int ticks) {
    Checkpointed out;
    play.run(wait);
    for (int i = 0; i < ticks && play.p().state != PlayerState::kDead; ++i) {
        play.run(1, press(&Controls::right));
        if (play.world.takeCheckpoint()) {
            out.saved = play.world;
            out.dying += play.p().state == PlayerState::kDead;
        }
    }
    return out;
}

// A checkpoint listed before a walker beside it: never kept on the tick the walker kills, and back at it, the
// walker can't kill for a while, each time.
void testCheckpointWalker() {
    Level level = flatLevel();
    level.objects.push_back(object("checkpoint", 8, 10));
    level.objects.push_back(object("walker", 10, 11, {{"dir", "left"}}));
    int dying = 0;
    for (int wait = 0; wait < 90; ++wait) {
        Play play(level);
        dying += walkToCheckpoint(play, wait, 200).dying;
    }
    CHECK(dying == 0);

    Play play(level);
    const Checkpointed kept = walkToCheckpoint(play, 0, 200);
    CHECK(kept.saved.has_value());
    for (int life = 0; life < 3; ++life) {
        play.world = *kept.saved;
        play.world.respawn();
        CHECK(play.p().safeTicks == kRespawnSafeTicks);
        play.run(kRespawnSafeTicks - 1);
        CHECK(play.p().state != PlayerState::kDead);
    }
}

// A shooter's darts crossing a checkpoint: never kept on the tick a dart hits, and back at it, the darts in flight
// miss for a while.
void testCheckpointDart() {
    Level level = flatLevel();
    level.objects.push_back(object("checkpoint", 8, 10));
    level.objects.push_back(object("shooter", 16, 11, {{"dir", "left"}, {"interval", "30"}}));
    int dying = 0;
    int kept = 0;
    int survived = 0;
    for (int wait = 0; wait < 60; ++wait) {
        Play play(level);
        const Checkpointed c = walkToCheckpoint(play, wait, 200);
        dying += c.dying;
        if (!c.saved)
            continue;
        ++kept;
        play.world = *c.saved;
        play.world.respawn();
        play.run(kRespawnSafeTicks - 1);
        survived += play.p().state != PlayerState::kDead;
    }
    CHECK(dying == 0);
    CHECK(kept > 0);
    CHECK(survived == kept);
}

// Back after a life lost, hazard tiles still kill.
void testRespawnHazard() {
    Level level = flatLevel();
    level.objects.push_back(object("checkpoint", 6, 10));
    for (int x = 9; x < 11; ++x)
        level.setTile(kFrontPlane, x, 11, tile::kSpikes);
    Play play(level);
    play.run(40, press(&Controls::right));
    CHECK(play.world.takeCheckpoint());
    play.run(200);
    play.world.respawn();
    play.run(40, press(&Controls::right));
    CHECK(play.p().state == PlayerState::kDead);
}

// Back after a life lost, the player is drawn blinking, 4 ticks on and 4 off.
void testRespawnBlinks() {
    Play play(flatLevel());
    play.run(10);
    play.world.respawn();
    const Art art;
    const auto drawn = [&](int safeTicks) {
        play.world.player().safeTicks = safeTicks;
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        Camera camera;
        camera.follow(play.world, s.w, s.h, true);
        drawWorld(s, play.world, art, camera);
        return s.pixels;
    };
    const auto plain = drawn(0);
    CHECK(drawn(kRespawnSafeTicks) == plain);
    CHECK(drawn(kRespawnSafeTicks - 6) != plain);
}

// A goal is remembered by its tile: deleting an object listed before it neither brings it back nor hides another.
void testGoalTaken() {
    Level level = flatLevel();
    level.objects.push_back(object("sign", 30, 11));
    level.objects.push_back(object("goal", 6, 11));
    level.objects.push_back(object("goal", 20, 11));
    Play play(level);
    play.run(60, press(&Controls::right));
    CHECK(play.world.carried().goals == 1);
    const std::set<std::string> taken = play.world.taken();
    CHECK(taken.size() == 1 && taken.count("test.lvl#6,11") == 1);
    level.objects.erase(level.objects.begin() + 1);
    Project project;
    const World again(level, "test.lvl", builtinTiles(), project, kNormal, Carried{}, taken);
    std::vector<int> goals;
    for (const Actor &a : again.actors())
        if (a.alive && a.type == ActorType::kItem && a.kind == int(ItemKind::kGoal))
            goals.push_back(a.x >> 8);
    CHECK(goals == std::vector<int>{20});
}

// Up at the exit, through its door: the level is done.
void testExit() {
    Level level = flatLevel();
    level.objects.push_back(object("exit", 3, 10));
    level.objects.push_back(object("sign", 6, 11, {{"text", "Hi there"}}));
    Play play(level);
    play.tap(&Controls::up);
    CHECK(play.p().state == PlayerState::kDoor);
    play.run(60);
    CHECK(play.world.outcome() == Outcome::kExited);

    Play read(level);
    read.run(40, press(&Controls::right));
    read.tap(&Controls::up);
    CHECK(read.world.takeMessage() == "Hi there");
    CHECK(read.world.takeMessage().empty());
}

Level mapLevel() {
    Level map;
    map.kind = LevelKind::kMap;
    map.create(30, 20);
    map.objects.push_back({"start", 3, 3, 1, 1, {}});
    return map;
}

// On the map: a jump at an entrance goes in; one done goes in only if it's to be replayed.
void testEntrance() {
    Level map = mapLevel();
    map.objects.push_back(object("entrance", 3, 3, {{"level", "a.lvl"}}));
    Play play(map);
    CHECK(play.world.isMap());
    play.tap(&Controls::jump);
    CHECK(play.world.outcome() == Outcome::kEnter);
    CHECK(play.world.enterLevel() == "a.lvl");
    play.world.cancelEnter();
    CHECK(play.world.outcome() == Outcome::kPlaying);

    Play done(map, kNormal, {"a.lvl"});
    done.tap(&Controls::jump);
    CHECK(done.world.outcome() == Outcome::kPlaying);
    map.objects.back().props["replay"] = "yes";
    Play replay(map, kNormal, {"a.lvl"});
    replay.tap(&Controls::jump);
    CHECK(replay.world.outcome() == Outcome::kEnter);
}

// A gate's tiles are there until its level is done; a teleporter takes the player to its target.
void testGateTeleport() {
    Level map = mapLevel();
    for (int y = 0; y < map.height; ++y)
        map.setTile(kFrontPlane, 6, y, tile::kMapGate);
    map.objects.push_back(object("gate", 6, 0, {{"level", "a.lvl"}}, 1, 20));
    Play shut(map);
    shut.run(60, press(&Controls::right));
    CHECK(shut.p().x < 6 * kTileUnits);
    Play open(map, kNormal, {"a.lvl"});
    open.run(60, press(&Controls::right));
    CHECK(open.p().x > 7 * kTileUnits);

    Level jump = mapLevel();
    jump.objects.push_back(object("teleport", 3, 3, {{"id", "t1"}, {"target", "t2"}}));
    jump.objects.push_back(object("teleport", 20, 15, {{"id", "t2"}, {"target", "t1"}}));
    Play go(jump);
    go.tap(&Controls::jump);
    CHECK(go.p().x == 20 * kTileUnits + kTileUnits / 2);
    CHECK(go.p().y == 16 * kTileUnits);
}

// Pogo bounces clear a wall the jump can't.
void testPogo() {
    Level level = flatLevel();
    for (int y = 7; y < 12; ++y)
        level.setTile(kFrontPlane, 8, y, tile::kStone);
    Play jump(level);
    for (int i = 0; i < 6; ++i) {
        jump.run(30, Controls{false, true, false, false, true, false, false});
        jump.run(10, press(&Controls::right));
    }
    CHECK(jump.p().x < 8 * kTileUnits);
    Play pogo(level);
    pogo.tap(&Controls::pogo);
    pogo.run(200, Controls{false, true, false, false, true, false, false});
    CHECK(pogo.p().x > 9 * kTileUnits);
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.gameplay",
           {
               {"items", [](const std::filesystem::path &) { testItems(); }},
               {"extra lives", [](const std::filesystem::path &) { testExtraLives(); }},
               {"many lives", [](const std::filesystem::path &) { testManyLives(); }},
               {"bad values", [](const std::filesystem::path &) { testBadValues(); }},
               {"skill", [](const std::filesystem::path &) { testSkill(); }},
               {"key door", [](const std::filesystem::path &) { testKeyDoor(); }},
               {"switch bridge", [](const std::filesystem::path &) { testSwitchBridge(); }},
               {"platform", [](const std::filesystem::path &) { testPlatform(); }},
               {"starts off", [](const std::filesystem::path &) { testStartsOff(); }},
               {"platform edges", [](const std::filesystem::path &) { testPlatformEdges(); }},
               {"enemy on platform", [](const std::filesystem::path &) { testEnemyOnPlatform(); }},
               {"enemies", [](const std::filesystem::path &) { testEnemies(); }},
               {"tough enemies", [](const std::filesystem::path &) { testToughEnemies(); }},
               {"hopper", [](const std::filesystem::path &) { testHopper(); }},
               {"flyer", [](const std::filesystem::path &) { testFlyer(); }},
               {"dropper", [](const std::filesystem::path &) { testDropper(); }},
               {"falling platform", [](const std::filesystem::path &) { testFallingPlatform(); }},
               {"holder", [](const std::filesystem::path &) { testHolder(); }},
               {"shooter", [](const std::filesystem::path &) { testShooter(); }},
               {"zapper", [](const std::filesystem::path &) { testZapper(); }},
               {"checkpoint", [](const std::filesystem::path &) { testCheckpoint(); }},
               {"checkpoint walker", [](const std::filesystem::path &) { testCheckpointWalker(); }},
               {"checkpoint dart", [](const std::filesystem::path &) { testCheckpointDart(); }},
               {"respawn hazard", [](const std::filesystem::path &) { testRespawnHazard(); }},
               {"respawn blinks", [](const std::filesystem::path &) { testRespawnBlinks(); }},
               {"goal taken", [](const std::filesystem::path &) { testGoalTaken(); }},
               {"exit", [](const std::filesystem::path &) { testExit(); }},
               {"entrance", [](const std::filesystem::path &) { testEntrance(); }},
               {"gate teleport", [](const std::filesystem::path &) { testGateTeleport(); }},
               {"pogo", [](const std::filesystem::path &) { testPogo(); }},
           });
