// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: a game's own enemy types, made of the engine's
// enemies' parts in game.ini's [enemy <name>] sections
// (docs/engines/platformer/formats/game-ini.md#enemy-types): read and
// written, each part and some together as they play, the engine's own
// enemies the same as types of their parts, kept by a saved game, made in
// the editor, checked, and drawn.

#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#if RELUVA_PLATFORMER_EDITOR
#include "tests/engines/platformer/unit/editing.h"
#endif

#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;
#if RELUVA_PLATFORMER_EDITOR
using reluva::platformer::editing::Editing;
#endif

namespace {

constexpr int kFloor = 12 * kTileUnits; // the top of flatLevel's floor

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

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}) {
    return {type, x, y, 1, 1, std::move(props)};
}

// A game's enemy of the kind at the tile.
LevelObject own(const std::string &kind, int x, int y, std::map<std::string, std::string> props = {}) {
    props["kind"] = kind;
    return object("enemy", x, y, std::move(props));
}

// A game with the types game.ini's text makes.
Project withTypes(const std::string &sections) {
    Project project;
    const Error e = parseProject("[game]\nengine=platformer\n" + sections, project);
    CHECK(!e);
    if (e)
        reluva::test::fail(e.message);
    return project;
}

struct Play {
    Project project;
    World world;

    Play(const Level &level, const Project &p, int skill = kNormal)
        : project(p), world(level, "test.lvl", builtinTiles(), project, skill, Carried{}) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    void tap(bool Controls::*key) {
        Controls in;
        in.*key = true;
        world.tick(in);
        world.tick({});
    }
    const Actor *find(ActorType type) const {
        for (const Actor &a : world.actors())
            if (a.alive && a.type == type)
                return &a;
        return nullptr;
    }
    Actor &enemy() { return const_cast<Actor &>(*find(ActorType::kEnemy)); }
    int count(ActorType type) const {
        return int(std::count_if(world.actors().begin(), world.actors().end(),
                                 [&](const Actor &a) { return a.alive && a.type == type; }));
    }
};

// Presses that walk the player to and fro, jumping and shooting now and then, the same for the same tick.
Controls pressesAt(int tick) {
    Controls in;
    const int phase = tick % 400;
    in.right = phase < 150;
    in.left = phase >= 200 && phase < 330;
    in.jump = tick % 90 < 10;
    in.shoot = tick % 45 == 0;
    return in;
}

// game.ini's [enemy] sections: read, written back the same, only what isn't the move's default written.
void testReadWrite() {
    const Project project = withTypes("[enemy puffer]\nlabel=Cloud Puffer\nmove=fly\nspeed=6\nshoot=90\n"
                                      "aim=player\nshoot_range=8\nlooks=dropper\nsprite=puff\nwings=4\n"
                                      "\n[enemy blob]\n"
                                      "\n[enemy leaper]\nhop=40\nhop_near=4\nedges=fall\nstomp=on\nshots=0\n");
    CHECK(project.enemies.size() == 3);
    const EnemyType &puffer = project.enemies[0];
    CHECK(puffer.name == "puffer" && puffer.label == "Cloud Puffer" && puffer.move == EnemyMove::kFly);
    CHECK(puffer.speed == 6 && puffer.shoot == 90 && puffer.aim == EnemyAim::kPlayer && puffer.shootRange == 8);
    CHECK(puffer.looks == 4 && puffer.sprite == "puff" && puffer.spriteName() == "puff");
    // The rest of a flyer's, as the engine's flyer has them.
    CHECK(puffer.wave == 12 && puffer.waveTicks == 90 && puffer.points == 200 && puffer.height == 12);
    CHECK((puffer.unused == std::vector<std::string>{"wings=4"}));
    // A section with nothing in it is a walker's parts.
    CHECK(project.enemies[1] == enemyDefaults(EnemyMove::kWalk, "blob"));
    const EnemyType &leaper = project.enemies[2];
    CHECK(leaper.move == EnemyMove::kWalk && leaper.hop == 40 && leaper.hopNear == 4 && !leaper.edges);
    CHECK(leaper.stomp && leaper.shots == 0 && leaper.spriteName() == "leaper");

    const std::string text = writeProject(project);
    CHECK(text.find("\n[enemy blob]\nmove=walk\n\n") != std::string::npos);
    CHECK(text.find("[enemy puffer]\nlabel=Cloud Puffer\nmove=fly\nspeed=6\nshoot=90\nshoot_range=8\naim=player\n"
                    "looks=dropper\nsprite=puff\nwings=4\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(text, back));
    CHECK(back == project);
    CHECK(writeProject(back) == text);
    CHECK(enemyTypeIndex(project, "leaper") == 2 && enemyTypeIndex(project, "nobody") == -1);
    // Every part's every choice, and each number's ends, read back as written.
    for (const EnemyPart &part : enemyParts()) {
        std::vector<std::string> values;
        for (const char *choice : part.choices)
            values.push_back(choice);
        if (part.choices.empty())
            values = {std::to_string(part.min), std::to_string(part.max)};
        for (const std::string &value : values) {
            EnemyType t = enemyDefaults(EnemyMove::kWalk, "t");
            CHECK(setEnemyPart(t, part.key, value) && enemyPartValue(t, part.key) == value);
            Project p;
            p.enemies.push_back(t);
            Project read;
            CHECK(!parseProject(writeProject(p), read) && read == p);
        }
    }
}

// A value a part can't have, a name a type can't have, or a type made twice refuses game.ini, with its line.
void testBadValues() {
    const auto refused = [](const std::string &sections, const std::string &why) {
        Project project;
        const Error e = parseProject("[game]\nengine=platformer\n" + sections, project);
        CHECK(e && e.message.find(why) != std::string::npos);
        if (!e || e.message.find(why) == std::string::npos)
            reluva::test::fail("for " + sections + ": " + e.message);
    };
    refused("[enemy a]\nmove=swim\n", "line 4: \"swim\" isn't a value move can have");
    refused("[enemy a]\nmove=hop\nspeed=-1\n", "line 5: \"-1\" isn't a value speed can have");
    refused("[enemy a]\nshots=51\n", "line 4: \"51\" isn't a value shots can have");
    refused("[enemy a]\nwidth=1\n", "line 4");
    refused("[enemy a]\nwave_ticks=1\n", "line 4");
    refused("[enemy a]\ngravity=yes\n", "line 4: \"yes\" isn't a value gravity can have");
    refused("[enemy a]\nsprite=../art\n", "line 4");
    refused("[enemy a]\nlooks=dragon\n", "line 4");
    refused("[enemy a]\nnot a setting\n", "line 4: a setting is key=value");
    refused("[enemy two words]\n", "line 3: an enemy type's name");
    refused("[enemy]\n", "line 3: an enemy type's name");
    refused("[enemy a]\n[enemy a]\n", "line 4: a second [enemy a]");
    // A section that only starts with the word is another's, kept whole.
    Project project;
    CHECK(!parseProject("[game]\nengine=platformer\n[enemyish]\nx=1\n", project) && project.enemies.empty());
    CHECK(project.unused.sections.size() == 1);
}

// Each of the engine's enemies plays tick for tick the same as a game's type made of the same parts.
void testBuiltinsAreParts() {
    struct Same {
        const char *builtin;
        ActorType type;
        const char *parts;
        std::map<std::string, std::string> props;
    };
    const std::vector<Same> sames = {
        {"walker", ActorType::kWalker, "move=walk\n", {}},
        {"hopper", ActorType::kHopper, "move=hop\n", {}},
        {"flyer", ActorType::kFlyer, "move=fly\n", {{"dir", "right"}}},
        {"charger", ActorType::kCharger, "move=charge\n", {}},
        {"dropper", ActorType::kDropper, "move=drop\n", {}},
        {"guard", ActorType::kGuard, "move=walk\nspeed=10\nshots=0\npause=40\nheight=22\nlooks=guard\n", {}},
        {"shooter", ActorType::kShooter, "move=fixed\n", {{"dir", "right"}}},
    };
    for (const Same &same : sames) {
        Level builtin = flatLevel();
        // A ceiling for the dropper to hang from, and walls to turn at.
        for (int x = 9; x < 20; ++x)
            builtin.setTile(kFrontPlane, x, 6, tile::kStone);
        for (int y = 0; y < 12; ++y) {
            builtin.setTile(kFrontPlane, 0, y, tile::kStone);
            builtin.setTile(kFrontPlane, 30, y, tile::kStone);
        }
        Level game = builtin;
        builtin.objects.push_back(object(same.builtin, 14, 7, same.props));
        builtin.objects.push_back(object(same.builtin, 22, 11, same.props));
        game.objects.push_back(own("same", 14, 7, same.props));
        game.objects.push_back(own("same", 22, 11, same.props));
        const Project project = withTypes(std::string("[enemy same]\n") + same.parts);
        for (const int skill : {kEasy, kNormal, kHard}) {
            Play a(builtin, project, skill);
            Play b(game, project, skill);
            bool alike = true;
            for (int t = 0; t < 1500 && alike; ++t) {
                a.world.tick(pressesAt(t));
                b.world.tick(pressesAt(t));
                if (a.world.outcome() == Outcome::kDied)
                    a.world.respawn();
                if (b.world.outcome() == Outcome::kDied)
                    b.world.respawn();
                alike = a.world.actors().size() == b.world.actors().size() &&
                        a.world.player().x == b.world.player().x && a.world.player().y == b.world.player().y &&
                        a.world.carried() == b.world.carried();
                for (size_t i = 0; alike && i < a.world.actors().size(); ++i) {
                    const Actor &x = a.world.actors()[i];
                    const Actor &y = b.world.actors()[i];
                    const bool enemy = isEnemyType(x.type);
                    alike = (enemy ? y.type == ActorType::kEnemy : x.type == y.type) && x.alive == y.alive &&
                            x.x == y.x && x.y == y.y && x.dir == y.dir && x.vy == y.vy && x.ground == y.ground &&
                            x.halfWidth == y.halfWidth && x.height == y.height && x.health == y.health &&
                            x.points == y.points && (x.state == y.state || (x.state == kPaused && y.speed > 0));
                }
                if (!alike)
                    reluva::test::fail(std::string(same.builtin) + " and its parts differ at tick " +
                                       std::to_string(t) + ", " + skillName(skill));
            }
        }
    }
}

// Walking: turning at edges, or walking off them; without gravity, across a gap at its height; at a speed of its own.
void testWalk() {
    Level level = flatLevel();
    for (int x = 18; x < 22; ++x)
        level.setTile(kFrontPlane, x, 12, 0);
    level.objects.push_back(own("turns", 16, 11, {{"dir", "right"}}));
    level.objects.push_back(own("falls", 16, 11, {{"dir", "right"}}));
    level.objects.push_back(own("floats", 16, 11, {{"dir", "right"}}));
    const Project project = withTypes("[enemy turns]\nspeed=16\n\n[enemy falls]\nedges=fall\n\n"
                                      "[enemy floats]\ngravity=off\n");
    Play play(level, project);
    play.run(200);
    const Actor &turns = play.world.actors()[0];
    const Actor &falls = play.world.actors()[1];
    const Actor &floats = play.world.actors()[2];
    CHECK(turns.y == kFloor && turns.x < 18 * kTileUnits);
    CHECK(!falls.alive || falls.y > kFloor);
    // Without gravity, the gap doesn't take it: it's past it at its own height, turned only by walls.
    CHECK(floats.y == kFloor && floats.x > 22 * kTileUnits);
    // A speed of 0 stands still, and doesn't turn about at an edge.
    Level edge = flatLevel();
    edge.setTile(kFrontPlane, 17, 12, 0);
    edge.objects.push_back(own("still", 16, 11, {{"dir", "right"}}));
    Play still(edge, withTypes("[enemy still]\nspeed=0\n"));
    const int x = still.enemy().x;
    for (int i = 0; i < 10; ++i) {
        still.run(1);
        CHECK(still.enemy().x == x && still.enemy().dir == 1);
    }
}

// A walker that hops: only while the player is near, keeping its way; a hopper's hops wait for the player too.
void testHop() {
    Level level = flatLevel();
    level.objects.push_back(own("leaper", 20, 11, {{"dir", "right"}}));
    const Project project = withTypes("[enemy leaper]\nhop=40\nhop_random=0\nhop_every=20\nhop_every_random=0\n"
                                      "hop_near=6\n");
    Play far(level, project);
    int top = kFloor;
    for (int i = 0; i < 300; ++i) {
        far.run(1);
        top = std::min(top, far.enemy().y);
    }
    CHECK(top == kFloor); // 17 tiles off, it walks
    Play near(level, project);
    near.world.placePlayer(17 * kTileUnits, kFloor);
    near.run(20); // its first on the ground, the second tick

    CHECK(near.enemy().ground);
    near.run(1);
    CHECK(!near.enemy().ground && near.enemy().vy == -40 + 4 && near.enemy().dir == 1); // gravity's first tick
    near.run(3);
    CHECK(near.enemy().y < kFloor);

    Level hopping = flatLevel();
    hopping.objects.push_back(own("hops", 25, 11));
    Play waits(hopping, withTypes("[enemy hops]\nmove=hop\nhop_near=3\n"));
    waits.run(2); // placed, it isn't on the ground till it has fallen a tick
    const int x = waits.enemy().x;
    waits.run(200);
    CHECK(waits.enemy().ground && waits.enemy().x == x);
}

// Flying: its own waves, and no drifting towards the player with follow=0.
void testFly() {
    Level level = flatLevel();
    level.objects.push_back(own("bat", 20, 5));
    Play play(level, withTypes("[enemy bat]\nmove=fly\nspeed=0\nwave=30\nwave_ticks=60\nfollow=0\n"));
    play.world.placePlayer(21 * kTileUnits, kFloor);
    const int home = play.enemy().homeY;
    int top = play.enemy().y;
    int bottom = top;
    for (int i = 0; i < 120; ++i) {
        play.run(1);
        top = std::min(top, play.enemy().y);
        bottom = std::max(bottom, play.enemy().y);
    }
    CHECK(play.enemy().homeY == home);
    CHECK(bottom - top == 60 * kUnit);
    CHECK(play.enemy().x == 20 * kTileUnits + kTileUnits / 2);

    // The widest, slowest waves keep to their height, up and down.
    Play slow(level, withTypes("[enemy bat]\nmove=fly\nspeed=0\nwave=64\nwave_ticks=6000\nfollow=0\n"));
    slow.world.placePlayer(21 * kTileUnits, kFloor);
    top = bottom = slow.enemy().y;
    for (int i = 0; i < 6000; ++i) {
        slow.run(1);
        top = std::min(top, slow.enemy().y);
        bottom = std::max(bottom, slow.enemy().y);
    }
    CHECK(top == home - 64 * kUnit && bottom == home + 64 * kUnit);
}

// Charging: it sees only its sight ahead, and charges at its own speed for its own time.
void testCharge() {
    Level level = flatLevel();
    level.objects.push_back(own("bull", 12, 11, {{"dir", "left"}}));
    const Project project = withTypes("[enemy bull]\nmove=charge\nspeed=0\nsight=4\ncharge_speed=20\n"
                                      "charge_ticks=10\n");
    Play play(level, project);
    play.run(30);
    CHECK(play.enemy().state == kMoving); // 9 tiles off
    play.world.placePlayer(9 * kTileUnits, kFloor);
    play.run(1);
    CHECK(play.enemy().state == kCharging);
    const int x = play.enemy().x;
    play.run(1);
    CHECK(play.enemy().x == x - 20);
    play.world.placePlayer(3 * kTileUnits, kFloor);
    play.run(9);
    CHECK(play.enemy().state == kMoving);
}

// Dropping: on a player within its reach across, waiting its own time where it lands, climbing back at its speed.
void testDrop() {
    Level level = flatLevel();
    for (int x = 15; x < 26; ++x)
        level.setTile(kFrontPlane, x, 4, tile::kStone);
    level.objects.push_back(own("spider", 20, 5));
    Play play(level, withTypes("[enemy spider]\nmove=drop\ndrop_across=4\ndrop_wait=5\nclimb=64\n"));
    play.world.placePlayer(17 * kTileUnits, kFloor);
    play.run(1);
    CHECK(play.enemy().state == kDropping);
    play.world.placePlayer(3 * kTileUnits, kFloor);
    play.run(80);
    CHECK(play.enemy().state == kRising || play.enemy().state == kHanging);
    play.run(60);
    CHECK(play.enemy().state == kHanging && play.enemy().y == play.enemy().homeY);
    CHECK(play.enemy().homeY == 5 * kTileUnits + 12 * kUnit); // hanging from its tile's top
}

// Shooting: darts its way, at the player's side, up and down; at its speed, every so often, and only within range.
void testShoot() {
    const auto dartOf = [](const std::string &parts, int playerX) {
        Level level = flatLevel();
        level.objects.push_back(own("gun", 20, 11, {{"dir", "right"}}));
        Play play(level, withTypes("[enemy gun]\n" + parts));
        play.world.placePlayer(playerX, kFloor);
        play.run(49);
        CHECK(play.count(ActorType::kDart) == 0);
        play.run(1);
        const Actor *dart = play.find(ActorType::kDart);
        return dart ? *dart : Actor{};
    };
    const Actor ahead = dartOf("move=fixed\nshoot=50\n", 3 * kTileUnits);
    CHECK(ahead.type == ActorType::kDart && ahead.vx == 48 && ahead.vy == 0);
    const Actor atPlayer = dartOf("move=fixed\nshoot=50\naim=player\ndart_speed=30\n", 3 * kTileUnits);
    CHECK(atPlayer.vx == -30 && atPlayer.x < 20 * kTileUnits);
    const Actor up = dartOf("move=fixed\nshoot=50\naim=up\n", 3 * kTileUnits);
    CHECK(up.vx == 0 && up.vy == -48);
    // Out of range, none; in range, one.
    CHECK(dartOf("move=fixed\nshoot=50\nshoot_range=5\n", 3 * kTileUnits).type != ActorType::kDart);
    CHECK(dartOf("move=fixed\nshoot=50\nshoot_range=5\n", 17 * kTileUnits).type == ActorType::kDart);
    // A difficulty's dart_interval stretches its time, as a shooter's.
    Level level = flatLevel();
    level.objects.push_back(own("gun", 20, 11));
    const Project project = withTypes("[enemy gun]\nmove=fixed\nshoot=100\n");
    CHECK(Play(level, project, kEasy).enemy().value == 150 && Play(level, project, kHard).enemy().value == 75);
}

// Shots: so many to stun it, never with shots=0, each one short of it stopping it a while; harmless to touch with
// touch=safe; its points, its stomp and its health bar its type's unless the object says otherwise.
void testFighting() {
    Level level = flatLevel();
    level.objects.push_back(own("tough", 7, 11, {{"dir", "left"}}));
    const Project project = withTypes("[enemy tough]\nspeed=0\nshots=3\npause=30\npoints=700\nboss=on\n\n"
                                      "[enemy wall]\nspeed=0\nshots=0\n\n[enemy soft]\ntouch=safe\n");
    Play play(level, project);
    CHECK(play.enemy().health == 3 && play.enemy().boss && play.enemy().points == 700);
    play.tap(&Controls::shoot);
    play.run(10);
    CHECK(play.enemy().health == 2 && play.enemy().speed > 0 && play.enemy().state == kMoving);
    for (int i = 0; i < 2; ++i) {
        play.run(40);
        play.tap(&Controls::shoot);
        play.run(10);
    }
    CHECK(play.enemy().state == kStunned && play.world.carried().score == 700);

    Level never = flatLevel();
    never.objects.push_back(own("wall", 7, 11, {{"shots", "2"}, {"points", "50"}}));
    Play shot(never, project);
    for (int i = 0; i < 4; ++i) {
        shot.tap(&Controls::shoot);
        shot.run(40);
    }
    CHECK(shot.enemy().state != kStunned && shot.count(ActorType::kShot) == 0 && shot.enemy().points == 0);

    // Touched, the soft one doesn't kill.
    Level touch = flatLevel();
    touch.objects.push_back(own("soft", 4, 11, {{"dir", "left"}}));
    Play soft(touch, project);
    soft.run(60);
    CHECK(soft.world.player().state != PlayerState::kDead);

    // The object's own properties over its type's.
    Level overridden = flatLevel();
    overridden.objects.push_back(own("tough", 9, 11, {{"shots", "1"}, {"points", "5"}, {"boss", "off"}}));
    Play o(overridden, project);
    CHECK(o.enemy().health == 1 && o.enemy().points == 5 && !o.enemy().boss);
    // A difficulty's extra shots, as for the engine's enemies.
    Project tougher = project;
    tougher.skills[kHard].extraShots = 2;
    CHECK(Play(level, tougher, kHard).enemy().health == 5);
}

// Pogo stomps by the type's stomp=on: the player bounces off it, and it takes a shot.
void testStomp() {
    Level level = flatLevel();
    level.objects.push_back(own("squash", 3, 11));
    Play play(level, withTypes("[enemy squash]\nspeed=0\nstomp=on\nshots=2\n"));
    play.world.placePlayer(3 * kTileUnits + kTileUnits / 2, 6 * kTileUnits);
    play.tap(&Controls::pogo);
    int health = play.enemy().health;
    for (int i = 0; i < 80 && health == 2; ++i) {
        play.run(1);
        health = play.enemy().health;
    }
    CHECK(health == 1 && play.world.player().state != PlayerState::kDead && play.world.player().vy < 0);
}

// Parts together: a flyer that shoots at the player, a walker that hops and shoots.
void testTogether() {
    Level level = flatLevel();
    level.objects.push_back(own("puffer", 15, 6, {{"dir", "right"}}));
    level.objects.push_back(own("leaper", 25, 11, {{"dir", "left"}}));
    const Project project = withTypes("[enemy puffer]\nmove=fly\nshoot=60\naim=player\n\n"
                                      "[enemy leaper]\nhop=40\nshoot=45\n");
    Play play(level, project);
    std::set<int> from;
    int darts = 0;
    bool hopped = false;
    for (int i = 0; i < 400; ++i) {
        play.run(1);
        hopped = hopped || play.world.actors()[1].y < kFloor;
        for (const Actor &a : play.world.actors())
            if (a.alive && a.type == ActorType::kDart && a.timer == 599) {
                ++darts;
                from.insert(a.vx);
            }
    }
    CHECK(hopped && darts >= 8);
    CHECK(from.count(-48) == 1); // the puffer's, at the player, to its left
    CHECK(play.world.actors()[0].y < 9 * kTileUnits);
}

// One that isn't a type of the game's, or names none, isn't in the level.
void testUnknown() {
    Level level = flatLevel();
    level.objects.push_back(own("nobody", 9, 11));
    level.objects.push_back(object("enemy", 10, 11));
    Play play(level, withTypes("[enemy somebody]\n"));
    CHECK(play.count(ActorType::kEnemy) == 0);
}

// A game saved in a level keeps its own enemies as they are, mid-hop, stopped by a shot, a dart on its way.
void testSaved() {
    Level level = flatLevel();
    level.objects.push_back(own("busy", 12, 11, {{"dir", "left"}}));
    level.objects.push_back(own("busy", 30, 11));
    level.objects.push_back(own("puffer", 20, 6));
    const Project project = withTypes("[enemy busy]\nhop=40\nhop_near=10\nshoot=50\naim=player\npause=30\n"
                                      "shots=4\n\n[enemy puffer]\nmove=fly\nshoot=70\n");
    Play played(level, project);
    const auto tick = [](World &world, int t) {
        world.tick(pressesAt(t));
        if (world.outcome() == Outcome::kDied)
            world.respawn();
    };
    // Saved once one is stopped by a shot, another is in the air and a dart flies.
    int at = 0;
    const auto busy = [&] {
        const auto &all = played.world.actors();
        const auto any = [&](auto test) { return std::any_of(all.begin(), all.end(), test); };
        return any([](const Actor &a) { return a.alive && a.type == ActorType::kEnemy && a.speed > 0; }) &&
               any([](const Actor &a) { return a.alive && a.type == ActorType::kEnemy && !a.ground && a.vy != 0; }) &&
               any([](const Actor &a) { return a.alive && a.type == ActorType::kDart; });
    };
    while (at < 5000 && !busy())
        tick(played.world, at++);
    CHECK(busy());
    const std::vector<std::string> saved = played.world.saveState();
    Play loaded(level, project);
    CHECK(loaded.world.loadState(saved));
    CHECK(loaded.world.saveState() == saved);
    for (int t = at; t < at + 900; ++t) {
        tick(played.world, t);
        tick(loaded.world, t);
    }
    CHECK(loaded.world.saveState() == played.world.saveState());
    // A type of another place in the game's list is another enemy: the saved state is refused.
    std::vector<std::string> changed = saved;
    for (std::string &line : changed)
        if (line.rfind("actor 1 ", 0) == 0 || line == "actor 1")
            line += " kind=1";
    bool found = false;
    for (const std::string &line : changed)
        found = found || line.find("kind=1") != std::string::npos;
    if (!found)
        changed.push_back("actor 1 kind=1");
    Play refused(level, project);
    CHECK(!refused.world.loadState(changed));
    // Its type taken out of game.ini, the level isn't as it was saved.
    Project fewer = project;
    fewer.enemies.pop_back();
    Play other(level, fewer);
    CHECK(!other.world.loadState(saved));
}

// Check: a type's parts that do nothing or undo each other, keys it doesn't know, an enemy of no type or of one the
// game hasn't, properties of one never stunned.
void testCheck() {
    const Project project = withTypes("[enemy odd]\nwave=20\nhop_every=9\nshoot_range=4\ncolour=red\n\n"
                                      "[enemy ghost]\nshots=0\ntouch=safe\n\n"
                                      "[enemy floaty]\ngravity=off\nhop=30\nedges=fall\n\n[enemy fine]\nmove=fly\n");
    Level level = flatLevel();
    level.objects.push_back({"exit", 30, 10, 1, 2, {}});
    level.objects.push_back(own("fine", 9, 11));
    level.objects.push_back(own("fien", 10, 11));
    level.objects.push_back(object("enemy", 11, 11));
    level.objects.push_back(own("ghost", 12, 11, {{"points", "100"}, {"target", "d1"}}));
    level.objects.push_back(object("door", 20, 10, {{"id", "d1"}}));
    std::vector<std::string> lines;
    for (const Problem &p : checkGame(project, {{"a.lvl", level}}, [](const std::string &) { return true; }))
        lines.push_back(p.line());
    const auto has = [&](const std::string &text) {
        const bool found = std::any_of(lines.begin(), lines.end(),
                                       [&](const std::string &l) { return l.find(text) != std::string::npos; });
        if (!found)
            reluva::test::fail("Check doesn't say: " + text);
    };
    has("game.ini: The enemy type odd sets wave, which does nothing for one that walks");
    has("game.ini: The enemy type odd sets hop_every, which does nothing for a walker that doesn't hop (hop=0)");
    has("game.ini: The enemy type odd sets shoot_range, which does nothing for one that doesn't shoot (shoot=0)");
    has("game.ini: The enemy type odd has no part called colour");
    has("game.ini: The enemy type ghost neither harms the player nor can be stunned, so it does nothing");
    has("game.ini: The enemy type floaty sets hop, which does nothing without gravity");
    has("game.ini: The enemy type floaty sets edges, which does nothing without gravity");
    has("a.lvl: The Game's Enemy at 10,11 is of the type fien, which game.ini doesn't make, so it isn't in the level "
        "(fine?)");
    has("a.lvl: The Game's Enemy at 11,11 has no Type");
    has("a.lvl: The ghost at 12,11 sets Points, which does nothing: its type is never stunned");
    // Never beaten, it would hold back the target of any it's fought with.
    has("a.lvl: The ghost at 12,11 sets Target, which does nothing: its type is never stunned");
    CHECK(std::none_of(lines.begin(), lines.end(),
                       [](const std::string &l) { return l.find("fine ") != std::string::npos; }));
    // An enemy of a type needs no target.
    CHECK(std::none_of(lines.begin(), lines.end(),
                       [](const std::string &l) { return l.find("has no target") != std::string::npos; }));
    CHECK(enemyTypeProblems(enemyDefaults(EnemyMove::kFixed, "gun")).empty());
    for (int m = 0; m < kEnemyMoves; ++m)
        CHECK(enemyTypeProblems(enemyDefaults(EnemyMove(m), "t")).empty());
}

// Drawn with its own frames where the game has them, else as the engine's enemy it looks like doing the same.
void testArt() {
    const Project project = withTypes("[enemy blob]\nlooks=charger\nmove=charge\n\n[enemy gun]\nmove=fixed\naim=up\n"
                                      "\n[enemy named]\nsprite=mine\n");
    Actor a;
    a.type = ActorType::kEnemy;
    a.kind = 0;
    Art art;
    art.setEnemyTypes(project.enemies);
    CHECK(enemyFrame(a, project.enemies[0], art, 0) == "charger0");
    a.state = kCharging;
    CHECK(enemyFrame(a, project.enemies[0], art, 0) == "charger.run0");
    a.state = kStunned;
    CHECK(enemyFrame(a, project.enemies[0], art, 0) == "charger.stun");
    a.state = kMoving;
    CHECK(enemyFrame(a, project.enemies[1], art, 0) == "shooter.up" &&
          enemyIcon(project.enemies[1], art) == "shooter.up");
    CHECK(enemyIcon(project.enemies[0], art) == "charger0");
    // Without its frames, the type that names its sprite is a problem; the others are drawn as their looks mean.
    std::vector<std::string> problems = art.enemyFrameProblems();
    CHECK(problems.size() == 1 && problems[0].find("The enemy type named names its sprite mine, but sprites.ini has "
                                                   "no mine0, so it's drawn as a walker") == 0);
    // With frames of its own: those, the stunned one as the first where it's missing, and none of them unknown.
    SpriteSheet sheet;
    sheet.image.w = 32;
    sheet.image.h = 16;
    sheet.image.rgba.assign(size_t(32 * 16 * 4), 255);
    sheet.frames["blob0"] = {0, 0, 16, 16, 8, 16};
    sheet.frames["blob1"] = {16, 0, 16, 16, 8, 16};
    sheet.frames["mine0"] = {0, 0, 16, 16, 8, 16};
    sheet.frames["stray"] = {0, 0, 16, 16, 8, 16};
    art.setOwnSprites(sheet);
    CHECK(enemyFrame(a, project.enemies[0], art, 0) == "blob0" && enemyFrame(a, project.enemies[0], art, 8) == "blob1");
    a.state = kStunned;
    CHECK(enemyFrame(a, project.enemies[0], art, 0) == "blob0");
    CHECK(enemyIcon(project.enemies[0], art) == "blob0");
    CHECK((art.unknownFrames() == std::vector<std::string>{"stray"}));
    problems = art.enemyFrameProblems();
    CHECK(problems.size() == 2 && problems[0].find("blob has no frame blob.stun") != std::string::npos &&
          problems[1].find("named has no frame mine.stun") != std::string::npos);
    // In play, drawn: something shows where it stands, as there isn't without it.
    Level level = flatLevel();
    const Level empty = level;
    level.objects.push_back(own("blob", 10, 11));
    Art plain;
    plain.setEnemyTypes(project.enemies);
    const auto drawn = [&](const Level &l) {
        const World world(l, "a.lvl", builtinTiles(), project, kNormal, Carried{});
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        drawWorld(s, world, plain, Camera{}, false);
        return s.pixels;
    };
    CHECK(drawn(level) != drawn(empty));
}

#if RELUVA_PLATFORMER_EDITOR
// The editor: types made, changed and taken out on the Game panel, each undone; placed from the Objects layer; saved
// in game.ini; one of no type shown by Check.
void testEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(ed.addEnemyType("puffer") && !ed.addEnemyType("puffer") && !ed.addEnemyType("two words"));
    CHECK(ed.project().enemies.size() == 1 && ed.project().enemies[0] == enemyDefaults(EnemyMove::kWalk, "puffer"));
    // Moving another way, what was the walker's default is the flyer's; what was set stays.
    CHECK(ed.setEnemyTypePart(0, "points", "300") && ed.setEnemyTypePart(0, "move", "fly"));
    CHECK(ed.project().enemies[0].speed == 10 && ed.project().enemies[0].points == 300 &&
          ed.project().enemies[0].height == 12);
    CHECK(!ed.setEnemyTypePart(0, "speed", "999") && !ed.setEnemyTypePart(0, "colour", "red"));
    CHECK(ed.setEnemyTypePart(0, "shoot", "80"));
    ed.undo();
    CHECK(ed.project().enemies[0].shoot == 0);
    ed.redo();
    CHECK(ed.project().enemies[0].shoot == 80);
    const int placed = ed.placeObject(std::string(Editor::kPlaceEnemy) + "puffer", 8, 11);
    CHECK(placed >= 0 && e.level().objects[size_t(placed)].type == "enemy" &&
          e.level().objects[size_t(placed)].prop("kind") == "puffer");
    CHECK(ed.placeObject(std::string(Editor::kPlaceEnemy) + "nobody", 9, 11) < 0);
    CHECK(ed.save());
    Project saved;
    CHECK(!loadProject(e.target.path, saved));
    CHECK(saved.enemies == ed.project().enemies);
    Level level;
    CHECK(!loadLevel(e.target.path / kLevelsFolder / "level1.lvl", level));
    CHECK(level.objects.back().type == "enemy" && level.objects.back().prop("kind") == "puffer");

    // Its frames drawn in the Pixels panel: begun from its look's, the flyer's, then the game's own.
    CHECK(!ed.editFramePixels("nobody0") && ed.editFramePixels("puffer0"));
    CHECK(ed.pixels().w == 16 && ed.pixels().h == 12);
    ed.pixelClick(0, 0, false, true);
    ed.closePixels();
    CHECK(ed.art().ownFrame("puffer0") && enemyIcon(ed.project().enemies[0], ed.art()) == "puffer0");
    CHECK(ed.save());
    Art drawn;
    drawn.setEnemyTypes(ed.project().enemies);
    CHECK(drawn.load(e.target.path).empty() && drawn.ownFrame("puffer0") && drawn.unknownFrames().empty());

    ed.deleteEnemyType(0);
    CHECK(ed.project().enemies.empty());
    ed.setLayer(Editor::Layer::kObjects);
    CHECK(ed.step());
    ed.undo();
    CHECK(ed.project().enemies.size() == 1);
    ed.redo();
    CHECK(ed.save());

    // On the Game panel's Enemies page: New, a name typed, and the type's parts there to set.
    e.sys.click(448, 10); // the toolbar's Game
    CHECK(ed.step());
    for (int i = 0; i < 8; ++i) {
        // Settings: back past Objects, the last, Items, Boosts, Weapons, Health, Episodes and Abilities to Enemies.
        e.sys.click(520, 178, MouseButton::kRight);
        CHECK(ed.step());
    }

    e.sys.click(470, 203); // New
    CHECK(ed.step());
    e.sys.type("leaper");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.project().enemies.size() == 1 && ed.project().enemies[0].name == "leaper");
    // The Moves row, after Enemy Type, the buttons and Parts.
    e.sys.click(520, 229);
    CHECK(ed.step());
    CHECK(ed.project().enemies[0].move == EnemyMove::kHop);
    ed.undo();
    CHECK(ed.project().enemies[0].move == EnemyMove::kWalk);

    // Chosen, an enemy with no target shows None for it, as any object does.
    const int chosen = ed.placeObject(std::string(Editor::kPlaceEnemy) + "leaper", 14, 11);
    ed.setLayer(Editor::Layer::kObjects);
    ed.chooseObject(chosen);
    CHECK(ed.step());
    const Surface unset = ed.screen();
    ed.setProp(chosen, "target", "None"); // a target named None, shown as an unset one is
    CHECK(ed.step());
    CHECK(ed.screen().pixels == unset.pixels);
    ed.deleteObject(chosen);

    // An enemy whose type is gone, for Check.
    ed.placeObject(std::string(Editor::kPlaceEnemy) + "leaper", 12, 11);
    ed.deleteEnemyType(0);
    CHECK(ed.save());
    Project now;
    CHECK(!loadProject(e.target.path, now));
    bool named = false;
    for (const Problem &p : checkGameFolder(e.target.path, now, builtinTiles()))
        named = named || p.text.find("of the type leaper, which game.ini doesn't make") != std::string::npos;
    CHECK(named);
}
#endif

// flatLevel with water from row 8 down to the floor, columns 10 to 30.
Level wetLevel() {
    Level level = flatLevel();
    for (int x = 10; x <= 30; ++x)
        for (int y = 8; y < 12; ++y)
            level.setTile(kFrontPlane, x, y, y == 8 ? tile::kWater : tile::kWaterDeep);
    return level;
}

// The highest an enemy's feet go, as height above where they start, over `ticks`.
int highest(Play &play, ActorType type, int ticks) {
    const int from = play.find(type)->y;
    int top = from;
    for (int i = 0; i < ticks; ++i) {
        play.run(1);
        top = std::min(top, play.find(type)->y);
    }
    return from - top;
}

// What of the enemies moves, tick by tick: the same in two worlds when these are.
std::vector<std::vector<int>> enemyMoves(const World &world) {
    std::vector<std::vector<int>> out;
    for (const Actor &a : world.actors())
        if (isEnemyType(a.type))
            out.push_back({a.x, a.y, a.vx, a.vy, a.dir, a.state, a.timer, int(a.ground), int(a.alive)});
    return out;
}

// game.ini's enemy_springs and enemy_water: on unless set to 0, and written only when off.
void testTileKeysReadWrite() {
    const Project on = withTypes("");
    CHECK(on.enemySprings && on.enemyWater);
    CHECK(writeProject(on).find("enemy_") == std::string::npos);
    const Project off = withTypes("enemy_springs=0\nenemy_water=0\n");
    CHECK(!off.enemySprings && !off.enemyWater);
    const std::string text = writeProject(off);
    CHECK(text.find("enemy_springs=0\nenemy_water=0\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(text, back) && back == off);
    const Project one = withTypes("enemy_water=0\n");
    CHECK(one.enemySprings && !one.enemyWater);
}

// A spring throws a walker that walks onto it, the engine's and a game's, as high as it throws the player; a flyer
// over it flies on as without it, and a stunned enemy lying on it stays.
void testEnemySpring() {
    Level level = flatLevel();
    level.setTile(kFrontPlane, 20, 12, tile::kSpring);
    level.objects.push_back(object("walker", 17, 11, {{"dir", "right"}}));
    Play walker(level, Project{});
    // Thrown at game.ini's spring, 80, with gravity 4: 76 + 72 ... + 4 units up.
    CHECK(highest(walker, ActorType::kWalker, 120) == 760);

    Level own = flatLevel();
    own.setTile(kFrontPlane, 20, 12, tile::kSpring);
    own.objects.push_back(::own("blob", 17, 11, {{"dir", "right"}}));
    // The game's own spring speed: 36 + 32 ... + 4.
    Play blob(own, withTypes("[player]\nspring=40\n[enemy blob]\n"));
    CHECK(highest(blob, ActorType::kEnemy, 120) == 180);

    // Without the spring, the flyer's way is the same.
    Level dry = flatLevel();
    dry.objects.push_back(object("flyer", 20, 10, {{"dir", "right"}}));
    Level sprung = dry;
    sprung.setTile(kFrontPlane, 20, 12, tile::kSpring);
    Play a(dry, Project{});
    Play b(sprung, Project{});
    for (int i = 0; i < 300; ++i) {
        a.run(1);
        b.run(1);
        CHECK(enemyMoves(a.world) == enemyMoves(b.world));
    }

    Level lying = flatLevel();
    lying.setTile(kFrontPlane, 20, 12, tile::kSpring);
    lying.objects.push_back(object("walker", 20, 11));
    Play stunned(lying, Project{});
    Actor &e = const_cast<Actor &>(*stunned.find(ActorType::kWalker));
    e.state = kStunned;
    e.ground = true;
    stunned.run(60);
    CHECK(stunned.find(ActorType::kWalker)->y == kFloor && stunned.find(ActorType::kWalker)->ground);
}

// Water slows a walker across by water_walk to walk, a hop goes lower, a dropper's fall slows towards water_fall;
// a flyer, and a walker without gravity, move in it as in air.
void testEnemyWater() {
    const auto across = [](const Level &level, const char *type) {
        Level placed = level;
        placed.objects.push_back(object(type, 15, 11, {{"dir", "right"}}));
        Play play(placed, Project{});
        const int from = play.find(ActorType::kWalker)->x;
        play.run(30);
        return play.find(ActorType::kWalker)->x - from;
    };
    CHECK(across(flatLevel(), "walker") == 30 * 8);
    CHECK(across(wetLevel(), "walker") == 30 * 8 * 12 / 24);

    const auto hop = [](const Level &level) {
        Level placed = level;
        placed.objects.push_back(own("frog", 15, 11));
        Play play(placed, withTypes("[enemy frog]\nmove=hop\nspeed=0\nhop_random=0\nhop_every=1\n"));
        return highest(play, ActorType::kEnemy, 60);
    };
    // Going up 32, 28 ... 4 a tick out of water; at half the speed, slowing as in air, 14, 10, 6, 2 in it.
    CHECK(hop(flatLevel()) == 144);
    CHECK(hop(wetLevel()) == 32);

    const auto drop = [](const Level &level) {
        Level placed = level;
        for (int x = 15; x < 26; ++x)
            placed.setTile(kFrontPlane, x, 1, tile::kStone);
        placed.objects.push_back(object("dropper", 20, 2));
        Play play(placed, Project{});
        play.world.placePlayer(20 * kTileUnits, kFloor);
        int fastest = 0;
        int ticks = 0;
        for (; ticks < 300 && play.find(ActorType::kDropper)->state != kLanded; ++ticks) {
            play.run(1);
            const Actor &d = *play.find(ActorType::kDropper);
            if ((d.y - d.height / 2) >> 8 >= 9)
                fastest = std::max(fastest, d.vy);
        }
        return std::make_pair(ticks, fastest);
    };
    const auto [dryTicks, dryFastest] = drop(flatLevel());
    const auto [wetTicks, wetFastest] = drop(wetLevel());
    // Into the water at its fastest fall, slowed by 6 a tick from the first in it.
    CHECK(dryFastest == 72 && wetFastest <= 72 - 6);
    CHECK(wetTicks > dryTicks + 20);

    // The flyer, and a walker that keeps its height, the same with the water as without it.
    for (const char *parts : {"move=fly\n", "gravity=off\n"}) {
        Level dry = flatLevel();
        dry.objects.push_back(own("it", 15, 10, {{"dir", "right"}}));
        Level wet = wetLevel();
        wet.objects = dry.objects;
        const Project project = withTypes(std::string("[enemy it]\n") + parts);
        Play a(dry, project);
        Play b(wet, project);
        for (int i = 0; i < 300; ++i) {
            a.run(1);
            b.run(1);
            CHECK(enemyMoves(a.world) == enemyMoves(b.world));
        }
    }
}

// With enemy_springs=0 and enemy_water=0, every enemy moves over springs and through water tick for tick as over
// plain ground and through air.
void testEnemyTilesOff() {
    Level plain = flatLevel();
    plain.objects.push_back(object("walker", 12, 11, {{"dir", "right"}}));
    plain.objects.push_back(object("hopper", 22, 11));
    plain.objects.push_back(object("charger", 28, 11, {{"dir", "left"}}));
    plain.objects.push_back(object("guard", 16, 11));
    plain.objects.push_back(object("dropper", 33, 2));
    plain.objects.push_back(object("flyer", 18, 9));
    plain.objects.push_back(own("leaper", 14, 11));
    for (int x = 31; x < 36; ++x)
        plain.setTile(kFrontPlane, x, 1, tile::kStone);
    Level tiled = wetLevel();
    tiled.objects = plain.objects;
    for (int x = 31; x < 36; ++x)
        tiled.setTile(kFrontPlane, x, 1, tile::kStone);
    for (const int x : {11, 19, 24, 29})
        tiled.setTile(kFrontPlane, x, 12, tile::kSpring);
    const Project project = withTypes("enemy_springs=0\nenemy_water=0\n[enemy leaper]\nhop=40\n");
    Play a(plain, project);
    Play b(tiled, project);
    // The player under the dropper, out of the water, so that it drops.
    a.world.placePlayer(33 * kTileUnits, kFloor);
    b.world.placePlayer(33 * kTileUnits, kFloor);
    // The same with them on, to show that the level has enemies on springs and in water.
    Play on(tiled, withTypes("[enemy leaper]\nhop=40\n"));
    on.world.placePlayer(33 * kTileUnits, kFloor);
    bool sprung = false;
    bool wet = false;
    bool differs = false;
    for (int i = 0; i < 1200; ++i) {
        a.run(1);
        b.run(1);
        on.run(1);
        CHECK(enemyMoves(a.world) == enemyMoves(b.world));
        differs = differs || enemyMoves(on.world) != enemyMoves(b.world);
        for (const Actor &e : b.world.actors()) {
            if (!isEnemyType(e.type))
                continue;
            sprung = sprung || (e.ground && b.world.tileAt(e.x >> 8, e.y >> 8).kind == TileKind::kSpring);
            wet = wet || b.world.tileAt(e.x >> 8, (e.y - e.height / 2) >> 8).kind == TileKind::kWater;
        }
    }
    CHECK(sprung && wet && differs);
}

// A game saved with an enemy in the air off a spring and another sinking in water plays on the same.
void testEnemyTilesSaved() {
    Level level = wetLevel();
    for (int x = 33; x < 38; ++x)
        level.setTile(kFrontPlane, x, 12, tile::kSpring);
    level.objects.push_back(object("walker", 34, 11, {{"dir", "right"}}));
    level.objects.push_back(object("hopper", 20, 11));
    Play played(level, Project{});
    played.run(1);
    int at = 1;
    const auto busy = [&] {
        const Actor &w = *played.find(ActorType::kWalker);
        const Actor &h = *played.find(ActorType::kHopper);
        return w.vy < 0 && !h.ground && h.vy > 0;
    };
    while (at < 3000 && !busy()) {
        played.run(1);
        ++at;
    }
    CHECK(busy());
    const std::vector<std::string> saved = played.world.saveState();
    Play loaded(level, Project{});
    CHECK(loaded.world.loadState(saved));
    for (int i = 0; i < 600; ++i) {
        played.run(1);
        loaded.run(1);
    }
    CHECK(loaded.world.saveState() == played.world.saveState());
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.enemies",
           {
               {"read write", [](const std::filesystem::path &) { testReadWrite(); }},
               {"bad values", [](const std::filesystem::path &) { testBadValues(); }},
               {"built-ins are parts", [](const std::filesystem::path &) { testBuiltinsAreParts(); }},
               {"walk", [](const std::filesystem::path &) { testWalk(); }},
               {"hop", [](const std::filesystem::path &) { testHop(); }},
               {"fly", [](const std::filesystem::path &) { testFly(); }},
               {"charge", [](const std::filesystem::path &) { testCharge(); }},
               {"drop", [](const std::filesystem::path &) { testDrop(); }},
               {"shoot", [](const std::filesystem::path &) { testShoot(); }},
               {"fighting", [](const std::filesystem::path &) { testFighting(); }},
               {"stomp", [](const std::filesystem::path &) { testStomp(); }},
               {"together", [](const std::filesystem::path &) { testTogether(); }},
               {"unknown", [](const std::filesystem::path &) { testUnknown(); }},
               {"saved", [](const std::filesystem::path &) { testSaved(); }},
               {"check", [](const std::filesystem::path &) { testCheck(); }},
               {"art", [](const std::filesystem::path &) { testArt(); }},
#if RELUVA_PLATFORMER_EDITOR
               {"editor", [](const std::filesystem::path &tmp) { testEditor(tmp); }},
#endif
               {"tile keys", [](const std::filesystem::path &) { testTileKeysReadWrite(); }},
               {"spring", [](const std::filesystem::path &) { testEnemySpring(); }},
               {"water", [](const std::filesystem::path &) { testEnemyWater(); }},
               {"tiles off", [](const std::filesystem::path &) { testEnemyTilesOff(); }},
               {"tiles saved", [](const std::filesystem::path &) { testEnemyTilesSaved(); }},
           });
