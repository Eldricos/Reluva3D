// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: what a level's objects do as the player meets
// them (docs/engines/platformer/systems/objects.md). Each level is made
// here of the engine's own tiles, with the player on a grass floor.

#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"

#include "tests/support/test.h"

#include <algorithm>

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
    CHECK(play.world.taken().count("test.lvl#6") == 1);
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
    kSuite("platformer.unit.gameplay", {
                                           {"items", [](const std::filesystem::path &) { testItems(); }},
                                           {"extra lives", [](const std::filesystem::path &) { testExtraLives(); }},
                                           {"skill", [](const std::filesystem::path &) { testSkill(); }},
                                           {"key door", [](const std::filesystem::path &) { testKeyDoor(); }},
                                           {"switch bridge", [](const std::filesystem::path &) { testSwitchBridge(); }},
                                           {"platform", [](const std::filesystem::path &) { testPlatform(); }},
                                           {"enemies", [](const std::filesystem::path &) { testEnemies(); }},
                                           {"tough enemies", [](const std::filesystem::path &) { testToughEnemies(); }},
                                           {"shooter", [](const std::filesystem::path &) { testShooter(); }},
                                           {"zapper", [](const std::filesystem::path &) { testZapper(); }},
                                           {"checkpoint", [](const std::filesystem::path &) { testCheckpoint(); }},
                                           {"exit", [](const std::filesystem::path &) { testExit(); }},
                                           {"entrance", [](const std::filesystem::path &) { testEntrance(); }},
                                           {"gate teleport", [](const std::filesystem::path &) { testGateTeleport(); }},
                                           {"pogo", [](const std::filesystem::path &) { testPogo(); }},
                                       });
