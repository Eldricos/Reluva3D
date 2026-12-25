// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: what a level's objects do as the player meets
// them (docs/engines/platformer/systems/objects.md). Each level is made
// here of the engine's own tiles, with the player on a grass floor.

#include "common/stream.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"
#include "image/image.h"

#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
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

// A gap of 4 tiles from column 10 with a bridge over it, off at first, named b1.
Level bridgeLevel() {
    Level level = flatLevel();
    for (int x = 10; x < 14; ++x)
        for (int y = 12; y < 16; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kBridge : 0);
    level.objects.push_back(object("bridge", 10, 12, {{"id", "b1"}}, 4, 1));
    return level;
}

bool bridged(const Play &play) {
    return play.world.level().tile(kFrontPlane, 11, 12) == tile::kBridge;
}

// A switch worked by Up, by a shot, or by either; one out of reach, by a shot only.
void testShotSwitch() {
    for (const char *by : {"up", "shot", "either"}) {
        const std::string way = by;
        Level level = bridgeLevel();
        level.objects.push_back(object("switch", 3, 11, {{"target", "b1"}, {"by", by}}));
        Play up(level);
        up.tap(&Controls::up);
        CHECK(bridged(up) == (way != "shot"));

        // Shot from 5 tiles away.
        level.objects.back().x = 8;
        Play shot(level);
        const int ammo = shot.world.carried().ammo;
        shot.tap(&Controls::shoot);
        shot.run(30);
        CHECK(shot.world.carried().ammo == ammo - 1);
        CHECK(bridged(shot) == (way != "up"));
        CHECK(shot.find(ActorType::kSwitch)->on == (way != "up"));
    }
    // High on a wall, out of reach: shot from below.
    Level high = bridgeLevel();
    high.objects.push_back(object("switch", 3, 7, {{"target", "b1"}, {"by", "shot"}}));
    Play shot(high);
    shot.run(1, press(&Controls::up));
    Controls aim;
    aim.up = true;
    aim.shoot = true;
    shot.run(1, aim);
    shot.run(30);
    CHECK(bridged(shot));
}

// With Ticks Back, a switch's target goes back after that long, the switch blinking and the time ticking; worked
// again while on, its time starts again.
void testTimedSwitch() {
    Level level = bridgeLevel();
    level.objects.push_back(object("switch", 3, 11, {{"target", "b1"}, {"ticks", "120"}}));
    Play play(level);
    play.world.takeSounds();
    play.run(1, press(&Controls::up)); // worked on this tick
    CHECK(bridged(play));
    const Actor &timed = *play.find(ActorType::kSwitch);
    std::set<std::string> frames;
    play.run(1);
    for (int i = 2; i < 120; ++i) {
        play.run(1);
        frames.emplace(actorFrame(timed, play.world.ticks()));
    }
    CHECK(bridged(play) && timed.on);
    CHECK(frames.size() == 2);
    const std::vector<Sfx> sounds = play.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kTick) >= 5);
    play.run(1);
    CHECK(!bridged(play) && !timed.on);
    CHECK(actorFrame(timed, play.world.ticks()) == "switch.off");

    Play again(level);
    again.tap(&Controls::up);
    again.run(58);
    again.tap(&Controls::up);
    again.run(100);
    CHECK(bridged(again));
    again.run(30);
    CHECK(!bridged(again));

    // Without Ticks Back, it stays.
    level.objects.back().props.erase("ticks");
    Play stays(level);
    stays.tap(&Controls::up);
    stays.run(1000);
    CHECK(bridged(stays));
}

// A wall made of a bridge, on at first, that a timed switch opens: it doesn't shut on the player, but waits till
// they're out of it.
void testTimedWall() {
    Level level = flatLevel();
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 8, y, tile::kStone);
    level.objects.push_back(object("bridge", 8, 9, {{"id", "w1"}, {"on", "on"}}, 1, 3));
    level.objects.push_back(object("switch", 3, 11, {{"target", "w1"}, {"ticks", "60"}}));
    Play play(level);
    play.tap(&Controls::up);
    CHECK(play.world.level().tile(kFrontPlane, 8, 10) == 0);
    // Into the opening, and waiting there past its time.
    for (int i = 0; i < 200 && play.p().x < 8 * kTileUnits + kTileUnits / 2; ++i)
        play.run(1, press(&Controls::right));
    play.run(100);
    CHECK(play.world.level().tile(kFrontPlane, 8, 10) == 0);
    play.run(30, press(&Controls::right));
    play.run(1);
    CHECK(play.world.level().tile(kFrontPlane, 8, 10) == tile::kStone);
    CHECK(play.p().x > 9 * kTileUnits);

    // A door a timed switch opens stays open.
    Level doors = flatLevel();
    for (int y = 9; y < 12; ++y)
        doors.setTile(kFrontPlane, 8, y, tile::kStone);
    doors.objects.push_back(object("door", 8, 9, {{"id", "d1"}}, 1, 3));
    doors.objects.push_back(object("switch", 3, 11, {{"target", "d1"}, {"ticks", "60"}}));
    Play door(doors);
    door.tap(&Controls::up);
    door.run(200);
    CHECK(door.world.level().tile(kFrontPlane, 8, 10) == 0);
    CHECK(!door.find(ActorType::kSwitch)->on);
}

// A floor plate works its target while the player stands on it, or a stunned enemy lies on it, and switches it back
// when they leave: at once, or with Ticks Back that long after, blinking meanwhile.
void testPlate() {
    Level level = bridgeLevel();
    level.objects.push_back(object("plate", 6, 11, {{"target", "b1"}}));
    Play play(level);
    const Actor &plate = *play.find(ActorType::kPlate);
    CHECK(actorFrame(plate, 0) == "plate.up");
    for (int i = 0; i < 200 && !plate.on; ++i)
        play.run(1, press(&Controls::right));
    CHECK(plate.on && bridged(play));
    CHECK(actorFrame(plate, play.world.ticks()) == "plate.down");
    play.run(200);
    CHECK(plate.on && bridged(play));
    // Jumped off it, and back.
    play.run(1, press(&Controls::jump));
    play.run(2);
    CHECK(!plate.on && !bridged(play));
    play.run(60);
    CHECK(plate.on && bridged(play));
    play.run(60, press(&Controls::left));
    CHECK(!plate.on && !bridged(play));

    level.objects.back().props["ticks"] = "90";
    Play timed(level);
    const Actor &held = *timed.find(ActorType::kPlate);
    for (int i = 0; i < 200 && !held.on; ++i)
        timed.run(1, press(&Controls::right));
    timed.run(30, press(&Controls::left));
    CHECK(!held.on && bridged(timed));
    std::set<std::string> frames;
    for (int i = 0; i < 40; ++i) {
        timed.run(1);
        frames.emplace(actorFrame(held, timed.world.ticks()));
    }
    CHECK(frames.size() == 2);
    CHECK(bridged(timed));
    timed.run(60);
    CHECK(!bridged(timed));

    // A walker over it doesn't press it; shot and lying on it, it does, for good.
    Level stunned = bridgeLevel();
    stunned.objects.push_back(object("plate", 6, 11, {{"target", "b1"}}));
    stunned.objects.push_back(object("walker", 6, 11, {{"dir", "left"}}));
    Play shoot(stunned);
    shoot.run(1);
    CHECK(!shoot.find(ActorType::kPlate)->on);
    shoot.tap(&Controls::shoot);
    shoot.run(200);
    CHECK(shoot.find(ActorType::kWalker)->state == kStunned);
    CHECK(shoot.find(ActorType::kPlate)->on && bridged(shoot));
    CHECK(shoot.p().x < 5 * kTileUnits);
}

// Two plates, or a timed switch and a plain one, on one target: one doesn't undo what the other holds, and once the
// last lets go the target is as it was before the first switched it.
void testSharedTarget() {
    Level plates = bridgeLevel();
    plates.objects.push_back(object("plate", 6, 11, {{"target", "b1"}}));
    plates.objects.push_back(object("plate", 7, 11, {{"target", "b1"}}));
    Play both(plates);
    const Actor *first = &both.world.actors()[0];
    const Actor *second = &both.world.actors()[0];
    for (const Actor &a : both.world.actors())
        if (a.type == ActorType::kPlate)
            (a.x < 7 * kTileUnits ? first : second) = &a;
    for (int i = 0; i < 200 && !(first->on && second->on); ++i)
        both.run(1, press(&Controls::right));
    CHECK(first->on && second->on && bridged(both));
    for (int i = 0; i < 200 && first->on; ++i)
        both.run(1, press(&Controls::right));
    CHECK(!first->on && second->on && bridged(both));
    for (int i = 0; i < 200 && second->on; ++i)
        both.run(1, press(&Controls::right));
    CHECK(!bridged(both));

    // The timed switch puts the bridge on; the plain one takes it off; the timed one's time running out leaves it
    // off, as it was before the timed one.
    Level switches = bridgeLevel();
    switches.objects.push_back(object("switch", 3, 11, {{"target", "b1"}, {"ticks", "120"}}));
    switches.objects.push_back(object("switch", 5, 11, {{"target", "b1"}}));
    Play mixed(switches);
    mixed.tap(&Controls::up);
    CHECK(bridged(mixed));
    for (int i = 0; i < 100 && mixed.p().x < 5 * kTileUnits + kTileUnits / 2; ++i)
        mixed.run(1, press(&Controls::right));
    mixed.tap(&Controls::up);
    CHECK(!bridged(mixed));
    mixed.run(150);
    CHECK(!bridged(mixed));
    // The plain switch again: on, for good.
    mixed.tap(&Controls::up);
    mixed.run(150);
    CHECK(bridged(mixed));

    // Two timed switches: on till the later one's time runs out.
    Level timed = bridgeLevel();
    timed.objects.push_back(object("switch", 3, 11, {{"target", "b1"}, {"ticks", "60"}}));
    timed.objects.push_back(object("switch", 5, 11, {{"target", "b1"}, {"ticks", "120"}}));
    Play two(timed);
    two.tap(&Controls::up);
    for (int i = 0; i < 100 && two.p().x < 5 * kTileUnits + kTileUnits / 2; ++i)
        two.run(1, press(&Controls::right));
    two.tap(&Controls::up);
    two.run(90);
    CHECK(bridged(two));
    two.run(40);
    CHECK(!bridged(two));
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

// Puts the player just over an enemy, as `state`, going at `vy`, its feet `feet` units above the enemy's top (below
// it, negative), and moves on a tick.
void comeDownOn(Play &play, const Actor &enemy, PlayerState state, int feet, int vy) {
    Player &p = play.world.player();
    p.state = state;
    p.x = enemy.x;
    p.y = enemy.y - enemy.height - feet;
    p.vy = vy;
    p.jumpTicks = 0;
    play.run(1);
}

// With Pogo Stuns on, an enemy landed on from above on the pogo stick takes it as a shot, and the player bounces off;
// otherwise, or from the side or below, or not on the pogo stick, it kills. A guard never takes one.
void testPogoStomp() {
    for (const char *type : {"walker", "hopper", "flyer", "charger", "dropper", "guard"}) {
        Level level = flatLevel();
        level.objects.push_back(object(type, 12, 11, {{"stomp", "on"}}));
        Play play(level);
        const Actor &enemy = play.world.actors().back();
        CHECK(enemy.stomp == (std::string(type) != "guard"));
    }

    const auto play = [](const std::string &type, const std::map<std::string, std::string> &props) {
        Level level = flatLevel();
        level.objects.push_back(object(type, 12, 11, props));
        return level;
    };
    {
        // Copied: stunned, it's worth points, whose popup is made in the actors' list.
        Play on(play("walker", {{"stomp", "on"}}));
        const Actor walker = *on.find(ActorType::kWalker);
        comeDownOn(on, walker, PlayerState::kPogo, kUnit, 40);
        CHECK(on.p().state == PlayerState::kPogo);
        CHECK(on.p().vy == -on.project.tuning.pogo);
        CHECK(on.p().y == walker.y - walker.height);
        CHECK(on.find(ActorType::kWalker)->state == kStunned);
        on.run(200);
        CHECK(on.p().state != PlayerState::kDead);
    }
    {
        // Two shots: two bounces, the first of them high with jump held.
        Play tough(play("charger", {{"stomp", "on"}}));
        const Actor charger = *tough.find(ActorType::kCharger);
        Player &p = tough.world.player();
        p.state = PlayerState::kPogo;
        p.x = charger.x;
        p.y = charger.y - charger.height - kUnit;
        p.vy = 40;
        Controls jump;
        jump.jump = true;
        tough.run(1, jump);
        CHECK(tough.p().vy == -tough.project.tuning.pogoHigh);
        const Actor once = *tough.find(ActorType::kCharger);
        CHECK(once.state != kStunned && once.health == 1);
        comeDownOn(tough, once, PlayerState::kPogo, kUnit, 40);
        CHECK(tough.find(ActorType::kCharger)->state == kStunned);
        CHECK(tough.p().state == PlayerState::kPogo);
    }
    {
        // A fall fast enough to reach the floor in the tick: the bounce off the floor doesn't make it one going up.
        Project fast;
        fast.tuning.maxFall = 240;
        Play down(play("walker", {{"stomp", "on"}}), kNormal, {}, fast);
        const Actor walker = *down.find(ActorType::kWalker);
        comeDownOn(down, walker, PlayerState::kPogo, kUnit, 240);
        CHECK(down.find(ActorType::kWalker)->state == kStunned);
        CHECK(down.p().state == PlayerState::kPogo);
    }
    const auto dies = [&](const std::string &type, const std::map<std::string, std::string> &props, PlayerState state,
                          int feet, int vy) {
        Play p(play(type, props));
        const Actor *enemy = nullptr;
        for (const Actor &a : p.world.actors())
            if (a.alive && a.type != ActorType::kItem)
                enemy = &a;
        comeDownOn(p, *enemy, state, feet, vy);
        return p.p().state == PlayerState::kDead;
    };
    CHECK(!dies("walker", {{"stomp", "on"}}, PlayerState::kPogo, kUnit, 40));
    CHECK(!dies("flyer", {{"stomp", "on"}}, PlayerState::kPogo, kUnit, 40));
    CHECK(dies("walker", {}, PlayerState::kPogo, kUnit, 40));
    CHECK(dies("walker", {{"stomp", "on"}}, PlayerState::kAir, kUnit, 40));
    CHECK(dies("guard", {{"stomp", "on"}}, PlayerState::kPogo, kUnit, 40));
    // The feet below its middle, or going up into it.
    CHECK(dies("walker", {{"stomp", "on"}}, PlayerState::kPogo, -9 * kUnit, 4));
    CHECK(dies("walker", {{"stomp", "on"}}, PlayerState::kPogo, -24 * kUnit, -40));

    // Bouncing into the level from above, onto a walker kept between two walls: stunned, and no one hurt.
    Level boxed = flatLevel();
    boxed.setTile(kFrontPlane, 11, 11, tile::kStone);
    boxed.setTile(kFrontPlane, 13, 11, tile::kStone);
    boxed.objects[0] = {"start", 12, 4, 1, 1, {}};
    boxed.objects.push_back(object("walker", 12, 11, {{"stomp", "on"}}));
    Play bounce(boxed);
    bounce.tap(&Controls::pogo);
    CHECK(bounce.p().state == PlayerState::kPogo);
    bounce.run(300);
    CHECK(bounce.find(ActorType::kWalker)->state == kStunned);
    CHECK(bounce.p().state == PlayerState::kPogo);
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

// The world drawn as the game's camera sees it at the start.
std::vector<uint8_t> drawn(const Level &level, const Art &art, bool keySymbols = true) {
    Play play(level);
    Surface s;
    s.create(320, 200, PixelFormat::kRGBA32);
    Camera camera;
    camera.follow(play.world, s.w, s.h, true);
    drawWorld(s, play.world, art, camera, keySymbols);
    return s.pixels;
}

// The same, each pixel its brightness alone, as it looks without colour.
std::vector<int> grey(const std::vector<uint8_t> &rgba) {
    std::vector<int> out;
    for (size_t i = 0; i + 3 < rgba.size(); i += 4)
        out.push_back(rgba[i] * 30 + rgba[i + 1] * 59 + rgba[i + 2] * 11);
    return out;
}

// A game's own art in `dir`: a plain picture `w` x `h` filled with one colour, and an ini saying what's in it.
void writeArt(const std::filesystem::path &dir, const std::string &file, int w, int h, Color c,
              const std::string &ini) {
    image::Image img;
    img.w = w;
    img.h = h;
    img.rgba.clear();
    for (int i = 0; i < w * h; ++i)
        img.rgba.insert(img.rgba.end(), {c.r, c.g, c.b, 255});
    std::filesystem::create_directories(dir);
    CHECK(writeFile(dir / (file + ".png"), image::encodePng(img)));
    CHECK(writeFile(dir / (file + ".ini"), std::vector<uint8_t>(ini.begin(), ini.end())));
}

// Each key colour's gem, holder and door has its own shape, told apart without its colour: in the engine's art, and
// drawn over a game's own art, which may have only colour, unless Key Symbols is off.
void testKeySymbols(const std::filesystem::path &tmp) {
    const SpriteSheet &sprites = builtinSprites();
    const auto mask = [&](const std::string &name, bool bright) {
        const SpriteFrame *f = sprites.find(name);
        std::vector<int> out;
        CHECK(f);
        if (!f)
            return out;
        for (int y = 0; y < f->h; ++y)
            for (int x = 0; x < f->w; ++x) {
                const uint8_t *px =
                    &sprites.image.rgba[(size_t(f->y + y) * size_t(sprites.image.w) + size_t(f->x + x)) * 4];
                out.push_back(bright ? px[0] * 30 + px[1] * 59 + px[2] * 11 : px[3]);
            }
        return out;
    };
    for (int a = 0; a < kKeyColors; ++a)
        for (int b = a + 1; b < kKeyColors; ++b) {
            const std::string one = kKeyColorNames[a];
            const std::string two = kKeyColorNames[b];
            CHECK(mask("item.key." + one, false) != mask("item.key." + two, false));
            CHECK(mask("holder.empty." + one, true) != mask("holder.empty." + two, true));
            CHECK(mask("holder." + one, true) != mask("holder." + two, true));
        }
    // A door's plate shows its symbol in the door's colour, the rest of it dark.
    const TileSet &tiles = builtinTiles();
    for (int c = 0; c < kKeyColors; ++c) {
        const int t = tile::kDoorRed + c;
        const int across = tiles.image.w / kTileSize;
        int wrong = 0;
        for (int y = 0; y < kKeySymbolSize; ++y)
            for (int x = 0; x < kKeySymbolSize; ++x) {
                const size_t px = size_t((t / across) * kTileSize + 4 + y) * size_t(tiles.image.w) +
                                  size_t((t % across) * kTileSize + 4 + x);
                const Color colour = {tiles.image.rgba[px * 4], tiles.image.rgba[px * 4 + 1],
                                      tiles.image.rgba[px * 4 + 2]};
                const Color dark = artColor('k');
                const bool lit = colour.r != dark.r || colour.g != dark.g || colour.b != dark.b;
                wrong += lit != inKeySymbol(c, x, y);
            }
        CHECK(wrong == 0);
    }

    // A level with one key gem, empty holder or door of a colour.
    const auto with = [](const std::string &type, const std::string &colour) {
        Level level = flatLevel();
        if (type == "door") {
            for (int y = 9; y < 12; ++y)
                level.setTile(kFrontPlane, 12, y, tile::kBrick);
            level.objects.push_back(object("door", 12, 9, {{"color", colour}}, 1, 3));
        } else {
            level.objects.push_back(object(type, 12, 11, {{"color", colour}}));
        }
        return level;
    };
    // The engine's own art isn't drawn over.
    const Art engine;
    for (const char *type : {"key", "holder", "door"})
        CHECK(drawn(with(type, "red"), engine, true) == drawn(with(type, "red"), engine, false));

    // A game whose gems are alike but for colour, and whose holder and tiles are one plain picture each.
    const std::filesystem::path game = tmp / "game";
    writeArt(game, "sprites", 32, 16, {170, 170, 170},
             "[frames]\nitem.key.red=0 0 12 12 6 12\nitem.key.blue=0 0 12 12 6 12\nholder.empty=16 0 16 16 8 16\n");
    writeArt(game, "tiles", 256, 32, {120, 120, 120}, "[tiles]\n");
    Art own;
    CHECK(own.load(game).empty());
    for (const char *type : {"key", "holder", "door"}) {
        CHECK(drawn(with(type, "red"), own, false) == drawn(with(type, "blue"), own, false));
        CHECK(grey(drawn(with(type, "red"), own, true)) != grey(drawn(with(type, "blue"), own, true)));
    }
    // An open door has no symbol.
    Level open = with("door", "red");
    open.objects.back().props["color"] = "none";
    CHECK(drawn(open, own, true) == drawn(open, own, false));
}

// What's drawn of what's outside the view, but whose sprite or beam reaches into it, is drawn.
void testDrawnNearView(const std::filesystem::path &tmp) {
    // A sign, which is drawn facing left, mirrored: its picture 100 pixels left of where it stands.
    const std::filesystem::path game = tmp / "game";
    writeArt(game, "sprites", 16, 16, {255, 0, 255}, "[frames]\nsign=0 0 16 16 -84 16\n");
    Art art;
    CHECK(art.load(game).empty());
    CHECK(art.reach() == 100);
    Level level = flatLevel();
    level.create(200, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects = {{"start", 3, 11, 1, 1, {}}};
    const std::vector<uint8_t> plain = drawn(level, art);
    // The view is 20 tiles across from the level's left; the sign's box at 25 is outside it, its picture inside.
    Level near = level;
    near.objects.push_back(object("sign", 25, 11));
    CHECK(drawn(near, art) != plain);
    Level far = level;
    far.objects.push_back(object("sign", 150, 11));
    CHECK(drawn(far, art) == plain);

    // A beam far longer than the view, both its ends outside it.
    Level tall;
    tall.create(40, 60);
    for (int x = 0; x < tall.width; ++x)
        tall.setTile(kFrontPlane, x, 59, tile::kGrass);
    tall.objects = {{"start", 3, 30, 1, 1, {}}, object("zapper", 8, 0, {{"on", "off"}}, 1, 59)};
    const Art engine;
    const std::vector<uint8_t> off = drawn(tall, engine);
    tall.objects.back().props["on"] = "on";
    CHECK(drawn(tall, engine) != off);
}

// A secret area's tiles drawn in front go once the player comes in, fading as they're drawn; it's found once, and
// counted. Its other tiles stay.
void testSecret() {
    Level level = flatLevel();
    for (int x = 10; x < 13; ++x)
        for (int y = 10; y < 12; ++y)
            level.setTile(kFrontPlane, x, y, tile::kSecretDirt);
    level.setTile(kBackPlane, 11, 10, tile::kCave);
    level.setTile(kFrontPlane, 11, 11, tile::kWater);       // drawn in front too, but it's water: it stays
    level.setTile(kFrontPlane, 13, 11, tile::kSecretStone); // outside it
    level.objects.push_back(object("secret", 10, 10, {}, 3, 2));
    Play play(level);
    CHECK(play.world.tally().secrets == 1 && play.world.tally().secretsFound == 0);
    play.world.takeSounds();
    int ticks = 0;
    while (play.world.tally().secretsFound == 0 && ticks++ < 200)
        play.run(1, press(&Controls::right));
    CHECK(play.world.tally().secretsFound == 1);
    const std::vector<Sfx> sounds = play.world.takeSounds();
    CHECK(std::count(sounds.begin(), sounds.end(), Sfx::kSecret) == 1);
    CHECK(play.world.level().tile(kFrontPlane, 12, 11) == 0 && play.world.level().tile(kFrontPlane, 10, 10) == 0);
    CHECK(play.world.level().tile(kBackPlane, 11, 10) == tile::kCave);
    CHECK(play.world.level().tile(kFrontPlane, 11, 11) == tile::kWater);
    CHECK(play.world.level().tile(kFrontPlane, 13, 11) == tile::kSecretStone);
    const Actor *secret = play.find(ActorType::kSecret);
    CHECK(secret && !secret->on && secret->timer > 0);

    // Fading: fewer of its pixels drawn each step, none once it's done.
    const Art art;
    const auto lit = [&] {
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        Camera camera;
        camera.follow(play.world, s.w, s.h, true);
        drawWorld(s, play.world, art, camera);
        int differ = 0;
        const int left = 10 * kTileSize - camera.x;
        const int top = 10 * kTileSize - camera.y;
        for (int y = top; y < top + 2 * kTileSize; ++y)
            for (int x = left + 2 * kTileSize; x < left + 3 * kTileSize; ++x)
                differ += s.row(y)[x * 4] != 0 || s.row(y)[x * 4 + 1] != 0 || s.row(y)[x * 4 + 2] != 0;
        return differ;
    };
    // The player has walked past its third column: only the fading tiles are drawn there.
    play.run(20, press(&Controls::right));
    const int early = lit();
    play.run(kSecretFade);
    CHECK(early > 0 && lit() == 0);
    // Walking through again finds nothing more.
    play.run(60, press(&Controls::left));
    CHECK(play.world.tally().secretsFound == 1);
}

// Stunned, an enemy is worth its points (each kind its own), shown rising; a guard, never stunned, none.
void testEnemyPoints() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 12, 11, {{"dir", "left"}}));
    Play play(level);
    play.tap(&Controls::shoot);
    play.run(40);
    CHECK(play.find(ActorType::kWalker)->state == kStunned);
    CHECK(play.world.carried().score == 100);
    const Actor *popup = play.find(ActorType::kPopup);
    CHECK(popup && popup->value == 100);

    Level set = flatLevel();
    set.objects.push_back(object("walker", 12, 11, {{"dir", "left"}, {"points", "750"}}));
    Play worth(set);
    worth.tap(&Controls::shoot);
    worth.run(40);
    CHECK(worth.world.carried().score == 750);

    Level none = flatLevel();
    none.objects.push_back(object("walker", 12, 11, {{"dir", "left"}, {"points", "0"}}));
    Play nothing(none);
    nothing.tap(&Controls::shoot);
    nothing.run(40);
    CHECK(nothing.find(ActorType::kWalker)->state == kStunned && nothing.world.carried().score == 0);
    CHECK(!nothing.find(ActorType::kPopup));

    for (const auto &[type, points] : {std::pair{"walker", 100},
                                       {"hopper", 200},
                                       {"flyer", 200},
                                       {"charger", 500},
                                       {"dropper", 200},
                                       {"guard", 0}}) {
        Level one = flatLevel();
        one.objects.push_back(object(type, 20, 11));
        CHECK(Play(one).world.actors().back().points == points);
    }
}

// The level's end: a time bonus for each second under its par, one for each secret found, one for every item
// collected; given once.
void testTally() {
    Project project;
    project.extraLife = 0;
    project.itemsBonus = 500;
    Level level = flatLevel();
    level.par = 30;
    for (int y = 10; y < 12; ++y)
        level.setTile(kFrontPlane, 8, y, tile::kSecretDirt);
    level.objects.push_back(object("secret", 8, 10, {}, 1, 2));
    level.objects.push_back(object("secret", 30, 10, {}, 1, 2));
    level.objects.push_back(object("points", 5, 11, {{"value", "200"}}));
    level.objects.push_back(object("drop", 6, 11));
    level.objects.push_back(object("exit", 12, 10));
    Play play(level, kNormal, {}, project);
    int ticks = 0;
    while (play.p().x < 12 * kTileUnits + kTileUnits / 2 && ticks++ < 200)
        play.run(1, press(&Controls::right));
    play.tap(&Controls::up);
    play.run(40);
    CHECK(play.world.outcome() == Outcome::kExited);
    const Tally t = play.world.tally();
    CHECK(t.shown() && t.par == 30 && t.seconds == int(play.world.ticks() / 60) && t.seconds < 30);
    CHECK(t.timeBonus == (30 - t.seconds) * 10);
    CHECK(t.secrets == 2 && t.secretsFound == 1 && t.secretBonus == 1000);
    CHECK(t.items == 2 && t.itemsTaken == 2 && t.itemsShown && t.itemsBonus == 500);
    const int64_t before = play.world.carried().score;
    CHECK(before == 200);
    play.world.awardBonus();
    play.world.awardBonus();
    CHECK(play.world.carried().score == before + t.total());

    // Too slow, an item left, no secrets in it: no bonus, and nothing to tally without a par.
    Level slow = flatLevel();
    slow.par = 1;
    slow.objects.push_back(object("points", 30, 11));
    slow.objects.push_back(object("exit", 3, 10));
    Play late(slow, kNormal, {}, project);
    late.run(70);
    late.tap(&Controls::up);
    late.run(40);
    CHECK(late.world.tally().total() == 0 && late.world.tally().shown());
    slow.par = 0;
    CHECK(!Play(slow).world.tally().shown());
    // Not awarded before the exit.
    Play early(level, kNormal, {}, project);
    early.world.awardBonus();
    CHECK(early.world.carried().score == 0);
}

// Each difficulty's settings: the enemies' speed and shots, the darts' interval. Normal, by default, is the game's.
void testDifficulty() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 20, 11, {{"dir", "right"}}));
    level.objects.push_back(object("shooter", 30, 11, {{"interval", "120"}}));
    const auto moved = [&](int skill, const Project &project) {
        Play play(level, skill, {}, project);
        play.run(1);
        const int x = play.find(ActorType::kWalker)->x;
        play.run(10);
        return play.find(ActorType::kWalker)->x - x;
    };
    const Project plain;
    CHECK(moved(kEasy, plain) == 60);
    CHECK(moved(kNormal, plain) == 80);
    CHECK(moved(kHard, plain) == 100);
    CHECK(Play(level, kEasy).find(ActorType::kShooter)->value == 180);
    CHECK(Play(level, kNormal).find(ActorType::kShooter)->value == 120);
    CHECK(Play(level, kHard).find(ActorType::kShooter)->value == 90);
    CHECK(Play(level, kHard).find(ActorType::kWalker)->health == 1);

    Project tough;
    tough.skills[kHard].extraShots = 2;
    tough.skills[kHard].enemySpeed = 200;
    tough.skills[kEasy].extraShots = -5;
    CHECK(moved(kHard, tough) == 160);
    CHECK(Play(level, kHard, {}, tough).find(ActorType::kWalker)->health == 3);
    CHECK(Play(level, kEasy, {}, tough).find(ActorType::kWalker)->health == 1);
}

// An enemy works its target once stunned; enemies with one target together, once the last of them is beaten,
// falling out of the level counting as beaten.
void testEnemyTarget() {
    Level level = flatLevel();
    for (int y = 9; y < 12; ++y)
        level.setTile(kFrontPlane, 15, y, tile::kDoorPlain);
    level.objects.push_back(object("door", 15, 9, {{"id", "gate"}}, 1, 3));
    level.objects.push_back(object("walker", 10, 11, {{"dir", "left"}, {"target", "gate"}}));
    Play one(level);
    one.tap(&Controls::shoot);
    one.run(30);
    CHECK(one.find(ActorType::kWalker)->state == kStunned);
    CHECK(one.world.level().tile(kFrontPlane, 15, 10) == 0);

    // Two, and a third over a pit, which falls out unstunned.
    Level arena = level;
    for (int y = 12; y < 16; ++y)
        arena.setTile(kFrontPlane, 25, y, 0);
    arena.objects.push_back(object("walker", 11, 11, {{"dir", "left"}, {"target", "gate"}, {"shots", "2"}}));
    arena.objects.push_back(object("walker", 25, 11, {{"dir", "right"}, {"target", "gate"}}));
    Play three(arena);
    three.run(90); // the third has fallen
    CHECK(three.count(ActorType::kWalker) == 2);
    CHECK(three.world.level().tile(kFrontPlane, 15, 10) == tile::kDoorPlain);
    three.tap(&Controls::shoot);
    three.run(20);
    CHECK(three.world.level().tile(kFrontPlane, 15, 10) == tile::kDoorPlain); // one of two stunned
    for (int i = 0; i < 2; ++i) {
        three.tap(&Controls::shoot);
        three.run(20);
    }
    CHECK(three.world.level().tile(kFrontPlane, 15, 10) == 0);

    // A bridge, switched once only: a stunned enemy falling out after doesn't switch it back.
    Level bridge = bridgeLevel();
    bridge.objects.push_back(object("walker", 6, 11, {{"dir", "left"}, {"target", "b1"}}));
    Play bridged(bridge);
    bridged.tap(&Controls::shoot);
    bridged.run(30);
    CHECK(bridged.world.level().tile(kFrontPlane, 11, 12) == tile::kBridge);
}

// An enemy with a Health Bar shows its shots left across the top while it's in view, gone once it's stunned.
void testBossBar() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 14, 11, {{"dir", "left"}, {"boss", "on"}, {"shots", "4"}}));
    Play play(level);
    const auto bar = [&] {
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        Camera camera;
        camera.follow(play.world, s.w, s.h, true);
        drawBossBar(s, play.world, camera);
        int red = 0;
        for (int x = 0; x < s.w; ++x) {
            const uint8_t *px = s.row(6) + x * 4;
            red += px[0] == 255 && px[1] == 85 && px[2] == 85;
        }
        return red;
    };
    CHECK(bar() == 120);
    CHECK(play.find(ActorType::kWalker)->maxHealth == 4);
    play.tap(&Controls::shoot);
    play.run(40);
    CHECK(play.find(ActorType::kWalker)->health == 3);
    CHECK(bar() == 90);
    const Box far = {100 * kTileUnits, 0, 120 * kTileUnits, kTileUnits};
    CHECK(!play.world.bossIn(far));
    for (int i = 0; i < 3; ++i) {
        play.tap(&Controls::shoot);
        play.run(40);
    }
    CHECK(play.find(ActorType::kWalker)->state == kStunned);
    CHECK(bar() == 0);
    // Without it, no bar.
    Level plain = flatLevel();
    plain.objects.push_back(object("charger", 14, 11, {{"dir", "right"}}));
    CHECK(!Play(plain).world.bossIn({0, 0, 40 * kTileUnits, 16 * kTileUnits}));
}

// A conveyor carries an enemy standing on it, and a stunned one lying there.
void testEnemyConveyor() {
    Level level = flatLevel();
    for (int x = 15; x < 35; ++x)
        level.setTile(kFrontPlane, x, 12, tile::kConveyorLeft);
    level.objects.push_back(object("walker", 25, 11, {{"dir", "right"}}));
    Play play(level);
    play.run(1);
    int x = play.find(ActorType::kWalker)->x;
    play.run(10);
    CHECK(play.find(ActorType::kWalker)->x == x + 10 * (8 - play.project.tuning.conveyor));
    Actor &walker = const_cast<Actor &>(*play.find(ActorType::kWalker));
    walker.state = kStunned;
    play.run(30);
    x = play.find(ActorType::kWalker)->x;
    play.run(10);
    CHECK(play.find(ActorType::kWalker)->x == x - 10 * play.project.tuning.conveyor);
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
               {"shot switch", [](const std::filesystem::path &) { testShotSwitch(); }},
               {"timed switch", [](const std::filesystem::path &) { testTimedSwitch(); }},
               {"timed wall", [](const std::filesystem::path &) { testTimedWall(); }},
               {"plate", [](const std::filesystem::path &) { testPlate(); }},
               {"shared target", [](const std::filesystem::path &) { testSharedTarget(); }},
               {"platform", [](const std::filesystem::path &) { testPlatform(); }},
               {"starts off", [](const std::filesystem::path &) { testStartsOff(); }},
               {"platform edges", [](const std::filesystem::path &) { testPlatformEdges(); }},
               {"enemy on platform", [](const std::filesystem::path &) { testEnemyOnPlatform(); }},
               {"enemies", [](const std::filesystem::path &) { testEnemies(); }},
               {"tough enemies", [](const std::filesystem::path &) { testToughEnemies(); }},
               {"pogo stomp", [](const std::filesystem::path &) { testPogoStomp(); }},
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
               {"secret", [](const std::filesystem::path &) { testSecret(); }},
               {"enemy points", [](const std::filesystem::path &) { testEnemyPoints(); }},
               {"tally", [](const std::filesystem::path &) { testTally(); }},
               {"difficulty", [](const std::filesystem::path &) { testDifficulty(); }},
               {"enemy target", [](const std::filesystem::path &) { testEnemyTarget(); }},
               {"boss bar", [](const std::filesystem::path &) { testBossBar(); }},
               {"enemy conveyor", [](const std::filesystem::path &) { testEnemyConveyor(); }},
               {"key symbols", [](const std::filesystem::path &tmp) { testKeySymbols(tmp); }},
               {"drawn near the view", [](const std::filesystem::path &tmp) { testDrawnNearView(tmp); }},
           });
