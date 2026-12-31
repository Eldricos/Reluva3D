// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: what a game may have beyond one hit and one gun, health, its weapons and boosts, as
// game.ini, play, saved games, Check and the status bar have them; and a game without them as it was
// (docs/engines/platformer/systems/objects.md#health-weapons-and-boosts).

#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/save.h"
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

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

// A level 60 x 16 with a grass floor whose top is row 12, the player's start at column 3, and an exit far off.
Level flatLevel() {
    Level level;
    level.create(60, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back(object("start", 3, 11));
    level.objects.push_back(object("exit", 55, 10, {}, 1, 2));
    return level;
}

// A game with health 3, a blaster that shoots three at once, one that fires held, and every boost.
Project healthGame() {
    Project p;
    p.health = 3;
    p.maxHealth = 5;
    p.boosts = (1 << kBoosts) - 1;
    Weapon spread;
    spread.name = "fan";
    spread.spread = 3;
    spread.spreadStep = 16;
    spread.ammo = 6;
    Weapon rapid;
    rapid.name = "stream";
    rapid.hold = true;
    rapid.every = 5;
    rapid.unlimited = true;
    rapid.pierce = true;
    rapid.damage = 2;
    p.weapons = {spread, rapid};
    return p;
}

struct Play {
    Project project;
    World world;

    Play(const Level &level, const Project &p, int players = 1)
        : project(p), world(level, "test.lvl", builtinTiles(), project, kNormal, Carried{}, {}, {}, players) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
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
    std::vector<const Actor *> all(ActorType type) const {
        std::vector<const Actor *> out;
        for (const Actor &a : world.actors())
            if (a.alive && a.type == type)
                out.push_back(&a);
        return out;
    }
};

Controls press(bool Controls::*key) {
    Controls in;
    in.*key = true;
    return in;
}

bool all(const std::string &) {
    return true;
}

bool has(const std::vector<Problem> &problems, const std::string &part) {
    return std::any_of(problems.begin(), problems.end(),
                       [&](const Problem &p) { return p.line().find(part) != std::string::npos; });
}

// game.ini's health, weapons and boosts: none written for a game without them; each read back as written; a
// weapon's name and parts checked.
void testProject() {
    const Project plain;
    const std::string text = writeProject(plain);
    for (const char *key : {"health", "[weapon", "boosts", "knock_back", "extra_health", "damage"})
        CHECK(text.find(key) == std::string::npos);
    Project p = healthGame();
    p.hazardDamage = 2;
    p.tuning.knockBack = 30;
    p.skills[kHard].extraHealth = -1;
    p.enemies.push_back(enemyDefaults(EnemyMove::kWalk, "brute"));
    p.enemies.back().damage = 2;
    const std::string written = writeProject(p);
    CHECK(written.find("\nhealth=3\n") != std::string::npos && written.find("\n[weapon fan]\n") != std::string::npos);
    CHECK(written.find("\nboosts=invincible,jump,speed,points\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(written, back) && back == p);
    CHECK(parseProject("[game]\nengine=platformer\n[weapon a b]\n", back));
    CHECK(parseProject("[game]\nengine=platformer\n[weapon w]\nspread=0\n", back));
    CHECK(parseProject("[game]\nengine=platformer\nboosts=invincible,fly\n", back));
    CHECK(healthAt(plain, kNormal, 0) == 0);
    CHECK(healthAt(p, kNormal, 0) == 3 && healthAt(p, kEasy, 0) == 4 && healthAt(p, kHard, 0) == 2);
    CHECK(healthAt(p, kNormal, 1) == 4 && healthAt(p, kNormal, 9) == 5);
}

// With health, an enemy's touch takes one and throws the player away from it, out of reach a while, blinking; the
// last one kills. Without, the first does, as ever.
void testHits() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 8, 11, {{"dir", "left"}}));
    Play play(level, healthGame());
    CHECK(play.world.player().health == 3);
    int hitAt = -1;
    for (int i = 0; i < 200 && hitAt < 0; ++i) {
        play.world.tick({});
        if (play.world.player().health == 2)
            hitAt = i;
    }
    CHECK(hitAt >= 0);
    const Player &p = play.world.player();
    CHECK(p.state == PlayerState::kAir && p.vx < 0 && p.vy < 0 && p.knock > 0);
    CHECK(p.safeTicks == play.project.tuning.hurtTicks);
    const std::vector<Sfx> sounds = play.world.takeSounds();
    CHECK(std::find(sounds.begin(), sounds.end(), Sfx::kHurt) != sounds.end());
    // Thrown back, it steers nothing: right held, it still goes left.
    play.world.tick(press(&Controls::right));
    CHECK(play.world.player().vx < 0);
    // Out of reach for its while, then, gone after, the walker takes the rest.
    for (int i = 0; i < 2000 && play.world.player().state != PlayerState::kDead; ++i) {
        const Actor *walker = play.find(ActorType::kWalker);
        Controls in;
        in.right = walker && walker->x > play.world.player().x;
        in.left = walker && walker->x < play.world.player().x;
        play.world.tick(in);
    }
    CHECK(play.world.player().state == PlayerState::kDead && play.world.player().health == 0);

    Play once(level, Project{});
    CHECK(once.world.player().health == 0);
    for (int i = 0; i < 200 && once.world.player().state != PlayerState::kDead; ++i)
        once.world.tick({});
    CHECK(once.world.player().state == PlayerState::kDead);
}

// An enemy type's damage and the hazards' are taken; a spike is out of reach while a hit is; falling out of the
// level kills whatever health is left.
void testDamage() {
    Project game = healthGame();
    game.health = 9;
    game.hazardDamage = 4;
    Level spikes = flatLevel();
    for (int x = 5; x < 9; ++x)
        spikes.setTile(kFrontPlane, x, 11, tile::kSpikes);
    Play spiked(spikes, game);
    for (int i = 0; i < 60 && spiked.world.player().health == 9; ++i)
        spiked.world.tick(press(&Controls::right));
    CHECK(spiked.world.player().health == 5 && spiked.world.player().state == PlayerState::kAir);

    Level pit = flatLevel();
    for (int x = 6; x < 10; ++x)
        for (int y = 12; y < 16; ++y)
            pit.setTile(kFrontPlane, x, y, 0);
    Play faller(pit, game);
    for (int i = 0; i < 300 && faller.world.player().state != PlayerState::kDead; ++i)
        faller.world.tick(press(&Controls::right));
    CHECK(faller.world.player().state == PlayerState::kDead);

    game.enemies.push_back(enemyDefaults(EnemyMove::kWalk, "brute"));
    game.enemies.back().damage = 6;
    Level brute = flatLevel();
    brute.objects.push_back(object("enemy", 8, 11, {{"kind", "brute"}, {"dir", "left"}}));
    Play hit(brute, game);
    for (int i = 0; i < 200 && hit.world.player().health == 9; ++i)
        hit.world.tick({});
    CHECK(hit.world.player().health == 3);
}

// Health back, never past full; a Health Up raises full for the game, up to max_health, and fills it.
void testPickups() {
    Level level = flatLevel();
    level.objects.push_back(object("health", 5, 11, {{"amount", "5"}}));
    level.objects.push_back(object("health_up", 8, 11, {{"amount", "4"}}));
    Project game = healthGame();
    Play play(level, game);
    CHECK(play.count(ActorType::kItem) == 2);
    play.world.tick({});
    // Hurt by hand, as a hit would.
    const_cast<Player &>(play.world.player()).health = 1;
    play.run(40, press(&Controls::right));
    CHECK(play.world.player().health == 3);
    play.run(40, press(&Controls::right));
    CHECK(play.world.carried().healthUps == 2 && play.world.fullHealth() == 5 && play.world.player().health == 5);

    // In a game without health, they aren't in the level, and Check says so.
    Play plain(level, Project{});
    CHECK(plain.count(ActorType::kItem) == 0);
    CHECK(has(checkGame(Project{}, {{"a.lvl", level}}, all), "without health"));
}

// Two players each have their own health; a lost life brings back full health; the saved world keeps it.
void testTwoAndState() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 8, 11, {{"dir", "left"}}));
    Play play(level, healthGame(), 2);
    for (int i = 0; i < 200 && play.world.player(0).health == 3 && play.world.player(1).health == 3; ++i)
        play.world.tick({});
    // Side by side at the start, both are hit; then one alone, healed, and the other not.
    CHECK(play.world.player(0).health == 2 && play.world.player(1).health == 2);
    const_cast<Player &>(play.world.player(1)).health = 3;
    CHECK(play.world.player(0).health == 2);
    play.run(3);
    const std::vector<std::string> state = play.world.saveState();
    Play again(level, healthGame(), 2);
    CHECK(again.world.loadState(state));
    CHECK(again.world.player(0).health == play.world.player(0).health &&
          again.world.player(1).health == play.world.player(1).health &&
          again.world.player(0).knock == play.world.player(0).knock);
    for (int i = 0; i < 60; ++i) {
        play.world.tick({});
        again.world.tick({});
    }
    CHECK(again.world.saveState() == play.world.saveState());
}

// A game without health, weapons or boosts saves its world, and plays, with none of their fields.
void testPlainState() {
    Level level = flatLevel();
    level.objects.push_back(object("walker", 8, 11, {{"dir", "left"}}));
    Play play(level, Project{});
    play.run(30, press(&Controls::shoot));
    for (const std::string &line : play.world.saveState())
        for (const char *key : {"health=", "knock=", "boost", "weapon", "health_ups"})
            CHECK(line.find(key) == std::string::npos || line.find("health=1") != std::string::npos ||
                  line.rfind("actor", 0) == 0);
    // The blaster as ever: one shot, the ammo spent.
    const Carried &c = play.world.carried();
    CHECK(c.ammo == 4 && c.weapon[0] == -1 && play.world.weaponOf(0) == nullptr && play.world.shotsOf(0) == 4);
}

// A weapon picked up is in hand; switched with its control; three shots at once fanned out, each spent; empty,
// the blaster is back.
void testWeapons() {
    Level level = flatLevel();
    level.objects.push_back(object("weapon", 5, 11, {{"weapon", "fan"}, {"amount", "2"}}));
    Play play(level, healthGame());
    play.run(30, press(&Controls::right));
    CHECK(play.world.carried().weapons == 1 && play.world.weaponOf(0) == &play.project.weapons[0]);
    CHECK(play.world.shotsOf(0) == 2);
    play.run(20);
    play.world.tick(press(&Controls::shoot));
    const std::vector<const Actor *> shots = play.all(ActorType::kShot);
    CHECK(shots.size() == 3);
    if (shots.size() == 3) {
        std::vector<int> ys;
        for (const Actor *s : shots)
            ys.push_back(s->vy);
        std::stable_sort(ys.begin(), ys.end(), [](int a, int b) { return a < b; });
        CHECK(ys == std::vector<int>({-16, 0, 16}));
        CHECK(shots[0]->kind == 0 && shots[0]->vx == shots[1]->vx);
    }
    CHECK(play.world.shotsOf(0) == 1);
    // The weapon's control: to the blaster, and back.
    play.world.tick({});
    play.world.tick(press(&Controls::weapon));
    CHECK(play.world.weaponOf(0) == nullptr);
    play.world.tick({});
    play.world.tick(press(&Controls::weapon));
    CHECK(play.world.weaponOf(0) == &play.project.weapons[0]);
    play.run(30);
    play.world.tick(press(&Controls::shoot));
    CHECK(play.world.weaponOf(0) == nullptr && play.world.shotsOf(0) == play.world.carried().ammo);
    // With none left, the control finds none but the blaster.
    play.world.tick({});
    play.world.tick(press(&Controls::weapon));
    CHECK(play.world.weaponOf(0) == nullptr);
}

// Held, a weapon that fires held shoots every `every` ticks, tick by tick, and never runs out.
void testRapidFire() {
    Play play(flatLevel(), healthGame());
    play.world.carried().weapons = 2;
    play.world.carried().weapon[0] = 1;
    std::vector<uint64_t> fired;
    for (int i = 0; i < 21; ++i) {
        play.world.takeSounds();
        play.world.tick(press(&Controls::shoot));
        const std::vector<Sfx> sounds = play.world.takeSounds();
        if (std::find(sounds.begin(), sounds.end(), Sfx::kShoot) != sounds.end())
            fired.push_back(play.world.ticks());
    }
    CHECK(fired.size() == 5);
    for (size_t i = 1; i < fired.size(); ++i)
        CHECK(fired[i] - fired[i - 1] == 5);
    CHECK(play.world.shotsOf(0) == -1);
    // A weapon of the game's, not held, fires once a press: the blaster.
    play.world.carried().weapon[0] = -1;
    play.run(30);
    play.world.takeSounds();
    play.run(30, press(&Controls::shoot));
    const std::vector<Sfx> once = play.world.takeSounds();
    CHECK(std::count(once.begin(), once.end(), Sfx::kShoot) == 1);
}

// A piercing shot goes through each enemy once, by its place among the actors: one that takes the place of another
// it went through, gone since, is hit. Here a boss's summons, one gone and another made in its place.
void testPierceReused() {
    Project game;
    const Error e = parseProject("[game]\nengine=platformer\n[weapon lance]\npierce=on\nunlimited=on\n"
                                 "[enemy boss]\nspeed=0\nshots=50\npattern=summon imp, rest 2\nsummons=1\n"
                                 "[enemy imp]\nspeed=0\nshots=5\ntouch=safe\n",
                                 game);
    CHECK(!e);
    Level level = flatLevel();
    level.objects.push_back(object("enemy", 1, 11, {{"kind", "boss"}}));
    Play play(level, game);
    play.world.carried().weapons = 1;
    play.world.carried().weapon[0] = 0;
    play.run(1);
    const auto actor = [&](size_t at) -> Actor & { return const_cast<Actor &>(play.world.actors()[at]); };
    const auto imp = [&]() {
        for (size_t i = 0; i < play.world.actors().size(); ++i)
            if (const Actor &a = play.world.actors()[i]; a.alive && a.type == ActorType::kEnemy && a.object < 0)
                return i;
        return play.world.actors().size();
    };
    const size_t first = imp();
    CHECK(first < play.world.actors().size());
    if (first >= play.world.actors().size())
        return;
    // In front of the player, then the shot through it.
    actor(first).x = play.world.player().x + 3 * kTileUnits;
    play.world.tick(press(&Controls::shoot));
    const Actor *shot = play.find(ActorType::kShot);
    for (int i = 0; i < 40 && shot && actor(first).health == 5; ++i) {
        play.world.tick({});
        shot = play.find(ActorType::kShot);
    }
    CHECK(shot && actor(first).health == 4);
    if (!shot)
        return;
    const size_t shotAt = size_t(shot - play.world.actors().data());
    // Gone, as one fallen out of the level: the next summoned takes its place, ahead of the shot.
    actor(first).alive = false;
    for (int i = 0; i < 4 && imp() != first; ++i)
        play.world.tick({});
    CHECK(imp() == first && actor(shotAt).alive);
    if (imp() != first)
        return;
    actor(first).x = actor(shotAt).x + 2 * kTileUnits;
    for (int i = 0; i < 20 && actor(first).health == 5; ++i)
        play.world.tick({});
    CHECK(actor(first).health == 4);
}

// Boosts: the higher jump, the speed, invincibility, double points; each for its seconds, saved with the world.
void testBoosts() {
    Level level = flatLevel();
    level.objects.push_back(object("boost", 5, 11, {{"boost", "speed"}, {"seconds", "2"}}));
    Play play(level, healthGame());
    play.run(30, press(&Controls::right));
    CHECK(play.world.player().boost == kBoostSpeed && play.world.player().boostTicks > 0);
    CHECK(play.world.player().vx == play.project.tuning.walk * play.project.tuning.boostWalk / 100);
    const std::vector<std::string> state = play.world.saveState();
    Play again(level, healthGame());
    CHECK(again.world.loadState(state) && again.world.player().boostTicks == play.world.player().boostTicks);
    play.run(120);
    CHECK(play.world.player().boost == kBoostNone && play.world.player().boostTicks == 0);

    // Higher.
    const auto top = [](Play &p) {
        int least = p.world.player().y;
        p.world.tick(press(&Controls::jump));
        for (int i = 0; i < 80; ++i) {
            p.world.tick(press(&Controls::jump));
            least = std::min(least, p.world.player().y);
        }
        return least;
    };
    Play low(flatLevel(), healthGame());
    Play high(flatLevel(), healthGame());
    Player &jumper = const_cast<Player &>(high.world.player());
    jumper.boost = kBoostJump;
    jumper.boostTicks = 600;
    CHECK(top(high) < top(low));

    // Invincible, a walker touched is stunned and nothing's lost.
    Level walker = flatLevel();
    walker.objects.push_back(object("walker", 8, 11, {{"dir", "left"}}));
    Play strong(walker, healthGame());
    Player &me = const_cast<Player &>(strong.world.player());
    me.boost = kBoostInvincible;
    me.boostTicks = 600;
    strong.run(300);
    CHECK(strong.world.player().health == 3 && strong.find(ActorType::kWalker)->state == kStunned);

    // Double points.
    Level points = flatLevel();
    points.objects.push_back(object("points", 5, 11, {{"value", "100"}}));
    Play doubled(points, healthGame());
    Player &rich = const_cast<Player &>(doubled.world.player());
    rich.boost = kBoostPoints;
    rich.boostTicks = 600;
    doubled.run(40, press(&Controls::right));
    CHECK(doubled.world.carried().score == 200);

    // A boost the game hasn't isn't in the level.
    Project none = healthGame();
    none.boosts = 0;
    Play without(level, none);
    CHECK(without.count(ActorType::kItem) == 0);
}

// A saved game keeps the health ups, weapons and shots, and what each has in hand; without them, none is written.
void testProgress() {
    Progress p;
    p.map = "world.lvl";
    const std::string plain = writeProgress(p);
    CHECK(plain.find("health") == std::string::npos && plain.find("weapon") == std::string::npos);
    p.healthUps = 2;
    p.weapons = {{"fan", 4}, {"stream", 0}};
    p.weapon = {"fan", ""};
    const std::string text = writeProgress(p);
    CHECK(text.find("\nhealth_ups=2\n") != std::string::npos && text.find("\nweapon=fan\n") != std::string::npos);
    Progress back;
    CHECK(!parseProgress(text, back) && back == p);
    CHECK(parseProgress("[saved game]\nmap=world.lvl\nweapons=fan\n", back));
}

// Check names a weapon game.ini doesn't make, a boost it hasn't, and health's settings in a game without it.
void testCheck() {
    Level level = flatLevel();
    level.objects.push_back(object("weapon", 5, 11, {{"weapon", "lance"}}));
    level.objects.push_back(object("boost", 7, 11, {{"boost", "jump"}}));
    Project game = healthGame();
    game.boosts = 1 << (kBoostSpeed - 1);
    const std::vector<Problem> problems = checkGame(game, {{"a.lvl", level}}, all);
    CHECK(has(problems, "lance, which game.ini doesn't make"));
    CHECK(has(problems, "boosts doesn't have"));
    Project unused;
    unused.hazardDamage = 3;
    unused.tuning.knockBack = 40;
    CHECK(has(checkGame(unused, {{"a.lvl", flatLevel()}}, all), "hazard_damage is set"));
    CHECK(has(checkGame(unused, {{"a.lvl", flatLevel()}}, all), "knock_back is set"));
    unused.skills[2].extraHealth = 2;
    CHECK(has(checkGame(unused, {{"a.lvl", flatLevel()}}, all), "[hard]'s extra_health is set"));
    CHECK(!has(checkGame(unused, {{"a.lvl", flatLevel()}}, all), "[easy]'s extra_health"));
    CHECK(!has(checkGame(Project{}, {{"a.lvl", flatLevel()}}, all), "health"));
    CHECK(!objectOffered("health", Project{}) && objectOffered("health", game) && objectOffered("walker", unused));
    CHECK(!objectOffered("weapon", Project{}) && !objectOffered("boost", Project{}));
}

// The art: each new frame on the engine's own sheet, none bigger than an item; a weapon's look as it says.
void testArt() {
    const SpriteSheet &sheet = builtinSprites();
    for (const char *name : {"item.health", "item.health_up", "item.weapon.blaster", "item.weapon.pellet",
                             "item.weapon.bolt", "shot.pellet0", "shot.bolt1", "item.boost.invincible",
                             "item.boost.jump", "item.boost.speed", "item.boost.points"}) {
        const SpriteFrame *f = sheet.find(name);
        CHECK(f && f->w <= 16 && f->h <= 16);
    }
    Weapon w;
    w.looks = 2;
    CHECK(weaponFrame(w, true, 0) == "item.weapon.bolt" && weaponFrame(w, false, 4) == "shot.bolt1");
    w.looks = 0;
    CHECK(weaponFrame(w, false, 0) == "shot0");
    CHECK(boostFrame(kBoostPoints) == "item.boost.points" && boostFrame(kBoostNone).empty());
}

Color at(const Surface &s, int x, int y) {
    const uint8_t *p = s.row(y) + size_t(x) * 4;
    return {p[0], p[1], p[2]};
}

// The status bar: a heart for each of full health, the lost ones hollow; a boost's seconds; a game without either
// drawn as ever, nothing under the score.
void testStatusBar() {
    const Art art;
    const auto drawn = [&](const World &world) {
        Surface s;
        s.create(320, 200, PixelFormat::kRGBA32);
        canvas::fill(s, 0, 0, 320, 200, {1, 2, 3});
        drawScoreBox(s, world, art);
        return s;
    };
    Play play(flatLevel(), healthGame());
    const_cast<Player &>(play.world.player()).health = 2;
    const Surface hearts = drawn(play.world);
    // Each heart's middle, 3 across and 2 down from its top left, the row's a pixel down: whole, then hollow.
    const auto middle = [&](int i) { return at(hearts, 6 + i * 8 + 3, 36 + 2); };
    CHECK(middle(0).r == 255 && middle(1).r == 255 && middle(2).r == 85);
    CHECK(at(hearts, 6 + 3 * 8 + 3, 38).r == 0);

    Play plain(flatLevel(), Project{});
    const Surface none = drawn(plain.world);
    CHECK(at(none, 10, 37).r == 1 && at(none, 10, 34).r == 1);

    Player &boosted = const_cast<Player &>(play.world.player());
    boosted.boost = kBoostSpeed;
    boosted.boostTicks = 5 * kTicksPerSecond;
    const Surface timed = drawn(play.world);
    CHECK(at(timed, 3, 48).r == 0);
}

// The weapon's control is a demo's W, as the others are their letters.
void testDemo() {
    Demo demo;
    demo.level = "level1.lvl";
    demo.ticks = {kPressWeapon | kPressRight, 0};
    const std::string text = writeDemo(demo);
    Demo back;
    CHECK(!parseDemo(text, back) && back.ticks == demo.ticks);
}

#if RELUVA_PLATFORMER_EDITOR
// The editor: weapons made, changed and taken out, each undone, and saved; a Weapon placed and its weapon set; the
// Game panel's three pages drawn; a game without health offering none of its objects.
void testEditor(const std::filesystem::path &tmp) {
    Editing e(tmp);
    Editor &ed = e.ed();
    CHECK(!objectOffered("weapon", ed.project()) && !objectOffered("health", ed.project()));
    CHECK(ed.addWeapon("fan") && !ed.addWeapon("fan") && !ed.addWeapon("two words"));
    CHECK(objectOffered("weapon", ed.project()));
    CHECK(ed.setWeaponPart(0, "spread", "3") && ed.setWeaponPart(0, "label", "Fan Gun"));
    CHECK(!ed.setWeaponPart(0, "spread", "99") && !ed.setWeaponPart(0, "colour", "red"));
    ed.undo();
    CHECK(ed.project().weapons[0].label.empty() && ed.project().weapons[0].spread == 3);
    ed.redo();
    const int placed = ed.placeObject("weapon", 8, 11);
    CHECK(placed >= 0);
    ed.setProp(placed, "weapon", "fan");
    CHECK(ed.save());
    Project saved;
    CHECK(!loadProject(e.target.path, saved) && saved.weapons == ed.project().weapons);
    CHECK(saved.weapons.size() == 1 && saved.weapons[0].shownName() == "Fan Gun");
    // Back from Player, the first, past Objects and Items to Boosts, Weapons and Health, each drawn.
    ed.setLayer(Editor::Layer::kObjects);
    CHECK(ed.step());
    e.sys.click(448, 10);
    CHECK(ed.step());
    for (int i = 0; i < 5; ++i) {
        e.sys.click(520, 178, MouseButton::kRight);
        CHECK(ed.step());
    }
    // On Health, its first row typed into: then its other numbers are there to set.
    e.sys.click(520, 187);
    CHECK(ed.step());
    e.sys.key(key::kBackspace);
    e.sys.type("3");
    e.sys.key(key::kReturn);
    CHECK(ed.step());
    CHECK(ed.project().health == 3 && objectOffered("health", ed.project()));
    ed.deleteWeapon(0);
    CHECK(ed.project().weapons.empty());
    ed.undo();
    CHECK(ed.project().weapons.size() == 1);
}
#endif

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.health",
           {
               {"game.ini", [](const std::filesystem::path &) { testProject(); }},
               {"hits", [](const std::filesystem::path &) { testHits(); }},
               {"damage", [](const std::filesystem::path &) { testDamage(); }},
               {"pickups", [](const std::filesystem::path &) { testPickups(); }},
               {"two players and state", [](const std::filesystem::path &) { testTwoAndState(); }},
               {"plain state", [](const std::filesystem::path &) { testPlainState(); }},
               {"weapons", [](const std::filesystem::path &) { testWeapons(); }},
               {"rapid fire", [](const std::filesystem::path &) { testRapidFire(); }},
               {"pierce and places reused", [](const std::filesystem::path &) { testPierceReused(); }},
               {"boosts", [](const std::filesystem::path &) { testBoosts(); }},
               {"saved game", [](const std::filesystem::path &) { testProgress(); }},
               {"check", [](const std::filesystem::path &) { testCheck(); }},
               {"art", [](const std::filesystem::path &) { testArt(); }},
               {"status bar", [](const std::filesystem::path &) { testStatusBar(); }},
               {"demo", [](const std::filesystem::path &) { testDemo(); }},
#if RELUVA_PLATFORMER_EDITOR
               {"editor", testEditor},
#endif
           });
