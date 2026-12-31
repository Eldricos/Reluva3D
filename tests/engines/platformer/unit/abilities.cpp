// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: abilities a game makes found, swimming, the pogo
// stick and shooting, as game.ini, saved games, levels, gates and Check
// have them (docs/engines/platformer/systems/objects.md#abilities).

#include "engines/platformer/formats/save.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/view.h"

#include "tests/support/test.h"

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::platformer;

namespace {

LevelObject object(const std::string &type, int x, int y, std::map<std::string, std::string> props = {}, int w = 1,
                   int h = 1) {
    return {type, x, y, w, h, std::move(props)};
}

// A level 40 x 16 with a grass floor whose top is row 12, the player's start at column 3, and an exit.
Level flatLevel() {
    Level level;
    level.create(40, 16);
    for (int x = 0; x < level.width; ++x)
        for (int y = 12; y < level.height; ++y)
            level.setTile(kFrontPlane, x, y, y == 12 ? tile::kGrass : tile::kDirt);
    level.objects.push_back(object("start", 3, 11));
    level.objects.push_back(object("exit", 30, 10, {}, 1, 2));
    return level;
}

// The same with a pool of water standing on the floor, columns 8 to 12, rows 9 to 11.
Level poolLevel() {
    Level level = flatLevel();
    for (int x = 8; x <= 12; ++x)
        for (int y = 9; y <= 11; ++y)
            level.setTile(kFrontPlane, x, y, y == 9 ? tile::kWater : tile::kWaterDeep);
    return level;
}

Carried carrying(int abilities) {
    Carried c;
    c.abilities = abilities;
    return c;
}

struct Play {
    Project project;
    World world;

    Play(const Level &level, int abilities, const std::set<std::string> &done = {})
        : world(level, "test.lvl", builtinTiles(), project, kNormal, carrying(abilities), {}, done) {}

    void run(int ticks, const Controls &in = {}) {
        for (int i = 0; i < ticks; ++i)
            world.tick(in);
    }
    int count(ActorType type) const {
        return int(std::count_if(world.actors().begin(), world.actors().end(),
                                 [&](const Actor &a) { return a.alive && a.type == type; }));
    }
};

Controls press(bool Controls::*key) {
    Controls in;
    in.*key = true;
    return in;
}

std::vector<std::string> lines(const std::vector<Problem> &problems) {
    std::vector<std::string> out;
    for (const Problem &p : problems)
        out.push_back(p.line());
    return out;
}

bool has(const std::vector<std::string> &lines, const std::string &line) {
    return std::find(lines.begin(), lines.end(), line) != lines.end();
}

bool all(const std::string &) {
    return true;
}

// Their names, read and written: between commas or spaces in, between commas out; a name that isn't one refused.
void testNames() {
    int bits = 0;
    CHECK(parseAbilities("pogo, shoot", bits) && bits == (kAbilityPogo | kAbilityShoot));
    CHECK(parseAbilities("shoot swim", bits) && bits == (kAbilitySwim | kAbilityShoot));
    CHECK(parseAbilities("", bits) && bits == 0);
    CHECK(!parseAbilities("swim, fly", bits) && bits == 0);
    CHECK(abilityNames(kAllAbilities) == "swim,pogo,shoot" && abilityNames(kAbilityShoot) == "shoot" &&
          abilityNames(0).empty());
    CHECK(abilityBit("pogo") == kAbilityPogo && abilityBit("none") == 0);
}

// game.ini's abilities: every one unless it says, written only when it isn't, `abilities=` for none.
void testProject() {
    Project p;
    CHECK(p.abilities == kAllAbilities);
    CHECK(writeProject(p).find("abilities") == std::string::npos);
    p.abilities = kAbilityPogo | kAbilityShoot;
    std::string text = writeProject(p);
    CHECK(text.find("\nabilities=pogo,shoot\n") != std::string::npos);
    Project back;
    CHECK(!parseProject(text, back) && back == p);
    p.abilities = 0;
    text = writeProject(p);
    CHECK(text.find("\nabilities=\n") != std::string::npos);
    CHECK(!parseProject(text, back) && back.abilities == 0);
    const Error bad = parseProject("[game]\nengine=platformer\nabilities=swim,fly\n", back);
    CHECK(bad && bad.message.find("line 3") != std::string::npos);
}

// A saved game keeps those found, not those the game starts with; an older one, with none, has found none.
void testSave() {
    Progress p;
    p.map = "world.lvl";
    CHECK(writeProgress(p).find("abilities") == std::string::npos);
    p.abilities = kAbilitySwim;
    const std::string text = writeProgress(p);
    CHECK(text.find("\nabilities=swim\n") != std::string::npos);
    Progress back;
    CHECK(!parseProgress(text, back) && back == p);
    CHECK(!parseProgress("[saved game]\nmap=world.lvl\n", back) && back.abilities == 0);
    CHECK(parseProgress("[saved game]\nmap=world.lvl\nabilities=dive\n", back));
}

// Without swim, water up to the middle of the body drowns the player; with it, they swim, as ever.
void testSwim() {
    Play swimmer(poolLevel(), kAllAbilities);
    swimmer.run(80, press(&Controls::right));
    CHECK(swimmer.world.player().state != PlayerState::kDead && swimmer.world.player().water);

    // At the pool's edge, as the middle of the feet goes in.
    Play sinker(poolLevel(), kAbilityPogo | kAbilityShoot);
    for (int i = 0; i < 80 && sinker.world.player().state != PlayerState::kDead; ++i)
        sinker.world.tick(press(&Controls::right));
    CHECK(sinker.world.player().state == PlayerState::kDead);
    CHECK(sinker.world.player().x >= 8 * kTileUnits && sinker.world.player().x < 8 * kTileUnits + 3 * kUnit);

    // Gone in at an exit whose middle is in water, from the dry tile beside it, the player goes on out of the level,
    // as nothing harms them going in.
    Level door = flatLevel();
    for (int y = 10; y <= 11; ++y)
        door.setTile(kFrontPlane, 30, y, tile::kWaterDeep);
    Play leaver(door, 0);
    leaver.world.placePlayer(30 * kTileUnits - kPlayerHalfWidth + kUnit, 12 * kTileUnits);
    leaver.world.tick(press(&Controls::up));
    CHECK(leaver.world.player().state == PlayerState::kDoor);
    leaver.run(60);
    CHECK(leaver.world.outcome() == Outcome::kExited);
}

// Without the pogo stick, its button does nothing, on the ground or in the air; without shoot, no shot is fired
// and no shot is spent.
void testPogoAndShoot() {
    Play none(flatLevel(), kAbilitySwim);
    none.world.tick(press(&Controls::pogo));
    CHECK(none.world.player().state == PlayerState::kGround);
    none.world.tick({});
    none.world.tick(press(&Controls::jump));
    none.world.tick(press(&Controls::pogo));
    CHECK(none.world.player().state == PlayerState::kAir);
    none.run(40);
    const int ammo = none.world.carried().ammo;
    none.world.takeSounds();
    none.world.tick(press(&Controls::shoot));
    CHECK(none.count(ActorType::kShot) == 0 && none.world.carried().ammo == ammo);
    const std::vector<Sfx> sounds = none.world.takeSounds();
    CHECK(std::find(sounds.begin(), sounds.end(), Sfx::kNoAmmo) == sounds.end());

    Play both(flatLevel(), kAllAbilities);
    both.world.tick(press(&Controls::pogo));
    CHECK(both.world.player().state == PlayerState::kPogo);
    both.run(80);
    both.world.tick(press(&Controls::shoot));
    CHECK(both.count(ActorType::kShot) == 1);
}

// A power-up: taken, its ability is had from then on, its message shown; one already had isn't in the level.
void testItem() {
    Level level = poolLevel();
    level.objects.push_back(object("ability", 6, 11, {{"ability", "swim"}, {"text", "You can swim!"}}));
    Play play(level, 0);
    CHECK(play.count(ActorType::kItem) == 1 && play.world.tally().items == 1);
    play.run(30, press(&Controls::right));
    CHECK(play.world.can(kAbilitySwim) && play.world.carried().abilities == kAbilitySwim);
    CHECK(play.count(ActorType::kItem) == 0 && play.world.tally().itemsTaken == 1);
    CHECK(play.world.takeMessage() == "You can swim!");
    play.run(60, press(&Controls::right));
    CHECK(play.world.player().state != PlayerState::kDead && play.world.player().water);

    Play had(level, kAbilitySwim);
    CHECK(had.count(ActorType::kItem) == 0 && had.world.tally().items == 0);

    // Without a message, none is shown; a game's own art or the engine's draws each kind.
    level.objects.back().props = {{"ability", "shoot"}};
    Play quiet(level, 0);
    quiet.run(30, press(&Controls::right));
    CHECK(quiet.world.can(kAbilityShoot) && !quiet.world.can(kAbilitySwim) && quiet.world.takeMessage().empty());
    const SpriteSheet &sprites = builtinSprites();
    for (const char *name : kAbilityNames) {
        const SpriteFrame *f = sprites.find(std::string("item.ability.") + name);
        CHECK(f && f->y + f->h <= sprites.image.h && f->x + f->w <= sprites.image.w);
    }
    Actor pogo;
    pogo.kind = int(ItemKind::kAbility);
    pogo.value = kAbilityPogo;
    CHECK(actorFrame(pogo, 0) == "item.ability.pogo");
}

// A level saved mid-play keeps what's had: the state's carried line has it, and it plays on the same.
void testState() {
    Level level = poolLevel();
    level.objects.push_back(object("ability", 6, 11, {{"ability", "swim"}}));
    Play play(level, 0);
    play.run(30, press(&Controls::right));
    const std::vector<std::string> state = play.world.saveState();
    Play again(level, 0);
    CHECK(again.world.loadState(state) && again.world.can(kAbilitySwim));
    play.run(60, press(&Controls::right));
    again.run(60, press(&Controls::right));
    CHECK(again.world.saveState() == play.world.saveState());
    // One the state says that isn't a set of abilities is refused.
    std::vector<std::string> bad = state;
    for (std::string &line : bad)
        if (line.rfind("carried ", 0) == 0)
            line += " abilities=99";
    Play other(level, 0);
    CHECK(!other.world.loadState(bad));
}

// A map's gate can need an ability: its tiles go as the map starts once it's had, alone or with the rest it needs.
void testGate() {
    const LevelObject swim = object("gate", 0, 0, {{"ability", "swim"}});
    CHECK(!gateOpen(swim, {}, 0, kAbilityPogo) && gateOpen(swim, {}, 0, kAbilitySwim));
    const LevelObject both = object("gate", 0, 0, {{"ability", "pogo"}, {"level", "a.lvl"}});
    CHECK(!gateOpen(both, {}, 0, kAllAbilities) && !gateOpen(both, {"a.lvl"}, 0, kAbilitySwim) &&
          gateOpen(both, {"a.lvl"}, 0, kAbilityPogo));
    // Its default needs none.
    CHECK(gateOpen(object("gate", 0, 0, {{"level", "a.lvl"}}), {"a.lvl"}, 0, 0));

    Level map;
    map.kind = LevelKind::kMap;
    map.create(20, 10);
    map.objects.push_back(object("start", 2, 2));
    map.setTile(kFrontPlane, 8, 2, tile::kMapWater);
    map.setTile(kBackPlane, 8, 2, tile::kMapWater);
    map.objects.push_back(object("gate", 8, 2, {{"ability", "swim"}}));
    Play shut(map, kAbilityPogo);
    CHECK(shut.world.level().tile(kFrontPlane, 8, 2) == tile::kMapWater);
    Play open(map, kAbilitySwim);
    CHECK(open.world.level().tile(kFrontPlane, 8, 2) == 0 &&
          open.world.level().tile(kBackPlane, 8, 2) == tile::kMapWater);
    // Across it now, by the back plane's water.
    open.run(120, press(&Controls::right));
    CHECK(open.world.player().x > 9 * kTileUnits);
    shut.run(120, press(&Controls::right));
    CHECK(shut.world.player().x < 8 * kTileUnits);
}

// Check: a gate needing an ability no one has, a switch only a shot works with no shooting, a power-up of one
// the game starts with; a gate needing an ability alone needs something.
void testCheck() {
    Level map;
    map.kind = LevelKind::kMap;
    map.create(20, 10);
    map.objects.push_back(object("start", 2, 2));
    map.setTile(kFrontPlane, 8, 2, tile::kMapWater);
    map.objects.push_back(object("gate", 8, 2, {{"ability", "swim"}}));
    map.objects.push_back(object("entrance", 4, 2, {{"level", "a.lvl"}}));
    Level a = flatLevel();
    a.final = true;
    a.objects.push_back(object("switch", 5, 11, {{"by", "shot"}, {"target", "b1"}}));
    a.objects.push_back(object("bridge", 6, 12, {{"id", "b1"}}, 4, 1));
    Project project;
    project.start = "world.lvl";
    project.abilities = kAbilityPogo;
    const std::vector<std::string> said = lines(checkGame(project, {{"world.lvl", map}, {"a.lvl", a}}, all));
    CHECK(has(said, "world.lvl: The Gate at 8,2 needs the ability swim, which the game doesn't start with and no "
                    "Power-Up gives, so it never opens"));
    CHECK(has(said, "a.lvl: The Switch at 5,11 is worked by a shot alone, but the game doesn't start with shoot and "
                    "no Power-Up gives it"));
    CHECK(std::none_of(said.begin(), said.end(),
                       [](const std::string &l) { return l.find("needs nothing") != std::string::npos; }));

    // Given by a power-up, neither is a problem; a power-up of one the game starts with is.
    a.objects.push_back(object("ability", 9, 11, {{"ability", "swim"}}));
    a.objects.push_back(object("ability", 10, 11, {{"ability", "shoot"}}));
    a.objects.push_back(object("ability", 11, 11, {{"ability", "pogo"}}));
    const std::vector<std::string> given = lines(checkGame(project, {{"world.lvl", map}, {"a.lvl", a}}, all));
    CHECK(std::none_of(given.begin(), given.end(), [](const std::string &l) {
        return l.find("never opens") != std::string::npos || l.find("shot alone") != std::string::npos;
    }));
    CHECK(has(given, "a.lvl: The Power-Up at 11,11 gives pogo, which the game starts with (game.ini's abilities), so "
                     "it's never there"));
    // In a game that starts with all, the default, every power-up is.
    CHECK(has(lines(checkGame(Project{}, {{"world.lvl", map}, {"a.lvl", a}}, all)),
              "a.lvl: The Power-Up at 9,11 gives swim, which the game starts with (game.ini's abilities), so it's "
              "never there"));
    // A power-up is a level's: on a map it does nothing.
    map.objects.push_back(object("ability", 3, 3));
    CHECK(has(lines(checkLevel(map, all)), "A Power-Up does nothing in a map at 3,3"));
}

} // namespace

static const reluva::test::Suite
    kSuite("platformer.unit.abilities",
           {
               {"names", [](const std::filesystem::path &) { testNames(); }},
               {"game.ini", [](const std::filesystem::path &) { testProject(); }},
               {"saved game", [](const std::filesystem::path &) { testSave(); }},
               {"swim", [](const std::filesystem::path &) { testSwim(); }},
               {"pogo and shoot", [](const std::filesystem::path &) { testPogoAndShoot(); }},
               {"item", [](const std::filesystem::path &) { testItem(); }},
               {"level state", [](const std::filesystem::path &) { testState(); }},
               {"gate", [](const std::filesystem::path &) { testGate(); }},
               {"check", [](const std::filesystem::path &) { testCheck(); }},
           });
