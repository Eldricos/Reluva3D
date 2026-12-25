// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: command posts, reinforcements, and who wins.

#include "engines/zero/battle/computer_soldiers.h"
#include "engines/zero/battle/conquest.h"
#include "engines/zero/battle/statistics.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>
#include <utility>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

constexpr float kStep = 1.0f / 30;
constexpr std::array<float, kHealthTypes> kPlain{1, 1, 1, 1, 1};

gfx::Mat4 at(float x, float z) {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 0, z, 1};
}

PostSetup post(const std::string &name, float z, int team, const Settings &settings = {}) {
    PostSetup out{name, 0, 0, at(0, z), {}};
    const Settings all = {{"Team", std::to_string(team)}, {"CaptureRegion", name},  {"SpawnPath", name},
                          {"CaptureTime", "10"},          {"NeutralizeTime", "12"}, {"ValueBleed", "10"}};
    for (const auto &[property, value] : all)
        out.properties.emplace_back(hashName(property), value);
    for (const auto &[property, value] : settings)
        out.properties.emplace_back(hashName(property), value);
    return out;
}

// A wide floor with posts along it, each with a ball round it to take it from.
Battlefield makeField(const std::vector<PostSetup> &posts) {
    CollisionWorld world;
    world.addFace({{-200, 0, -200}, {-200, 0, 200}, {200, 0, 200}, {200, 0, -200}}, Stops::kAll, -1);
    world.finish();
    World map;
    std::vector<MapPath> paths;
    for (const PostSetup &each : posts) {
        map.regions.push_back({WorldRegion::Shape::kSphere, each.name, each.place, {8, 0, 0}, {}});
        paths.push_back({each.name, {{{each.place[12] + 20, 0, each.place[14]}, 0}}});
    }
    Battlefield out;
    out.take(std::move(world), std::move(map), std::move(paths), posts);
    return out;
}

MissionSetup makeSetup() {
    MissionSetup setup;
    for (size_t team = 1; team <= 2; ++team) {
        TeamSetup &each = setup.teams[team];
        each.name = team == 1 ? "Alliance" : "Empire";
        each.side = team == 1 ? Side::kAlliance : Side::kEmpire;
        each.classes = {{"man", 3}, {"scout", 1}};
        each.units = 4;
        each.reinforcements = 20;
        each.relations.fill(Relation::kEnemy);
        each.relations[team] = Relation::kFriend;
        each.bleeds = {{1, 3}, {11, 2}};
    }
    setup.spawnPeriod = 5;
    setup.spawnStep = 0.1f;
    return setup;
}

struct Level {
    explicit Level(const std::filesystem::path &dir) {
        const Data all = chunk(
            tag("ucfb"), join({classOf(tag("entc"), "soldier", "man", {}), classOf(tag("entc"), "soldier", "scout", {}),
                               classOf(tag("entc"), "soldier", "hero", {{"CapturePosts", "0"}})}));
        std::filesystem::create_directories(dir);
        std::ofstream out(dir / "one.lvl", std::ios::binary);
        out.write(reinterpret_cast<const char *>(all.data()), std::streamsize(all.size()));
        out.close();
        CHECK(!catalog.open(dir));
    }
    Catalog catalog;
};

std::vector<ConquestEvent> run(Battle &battle, Conquest &conquest, float seconds) {
    std::vector<ConquestEvent> out;
    for (float t = 0; t < seconds - kStep / 2; t += kStep) {
        battle.update(kStep);
        conquest.update(kStep, battle.takeEvents());
        const auto events = conquest.takeEvents();
        out.insert(out.end(), events.begin(), events.end());
    }
    return out;
}

// How long until something comes of the same soldiers near a post.
float until(CommandPost &post, const std::array<int, kTeams> &near, CommandPost::Change what) {
    for (float t = 0; t < 60; t += kStep)
        if (post.update(kStep, near) == what)
            return t;
    return -1;
}

void testPost(const std::filesystem::path &) {
    using Change = CommandPost::Change;
    const Battlefield field = makeField({post("one", 0, 2)});
    CommandPost one(field.posts()[0], field);
    CHECK(one.team() == 2 && one.bleedValue() == 10 && one.spawns().size() == 1);
    CHECK(one.isNear({7, 0, 0}) && !one.isNear({9, 0, 0}));
    // Its own side near does nothing; one of the others lets it go, then takes it.
    CHECK(until(one, {0, 0, 3}, Change::kLost) < 0);
    CHECK(std::abs(until(one, {0, 1}, Change::kLost) - 12) < 0.1f);
    CHECK(one.team() == 0 && one.taker() == 1);
    CHECK(until(one, {0, 1, 1}, Change::kCaptured) < 0); // not while both are there
    CHECK(std::abs(until(one, {0, 1}, Change::kCaptured) - 10) < 0.1f);
    CHECK(one.team() == 1);
    // Two are half as fast again.
    CHECK(std::abs(until(one, {0, 0, 2}, Change::kLost) - 8) < 0.1f);
    // What the first side did has to be undone first.
    one.update(4, {0, 0, 1});
    CHECK(std::abs(one.taken() - 0.4f) < 0.01f);
    CHECK(std::abs(until(one, {0, 1}, Change::kCaptured) - 14) < 0.1f);
    // Attacked with its own there to say so, then left alone.
    CHECK(one.update(kStep, {0, 1, 1}) == Change::kUnderAttack);
    CHECK(one.update(kStep, {0, 1, 1}) == Change::kNone);
    CHECK(one.update(kStep, {0, 1}) == Change::kSaved && one.lost() == 0);
}

void testWaves(const std::filesystem::path &dir) {
    const Level level(dir);
    ClassBook book(level.catalog);
    const Battlefield field = makeField({post("one", -100, 1), post("two", 100, 2)});
    MissionSetup setup = makeSetup();
    setup.teams[1].bleeds.clear();
    setup.teams[2].bleeds.clear();
    Battle battle(book, field.world(), 1);
    Conquest conquest(battle, field, setup, 0, 1);
    CHECK(conquest.characters().size() == 8);
    const int me = conquest.addPlayer(1);
    CHECK(me >= 0 && conquest.character(me).player);
    run(battle, conquest, 6);
    // All but the player, who hasn't chosen yet.
    CHECK(conquest.team(1).living == 3 && conquest.team(2).living == 4);
    CHECK(conquest.team(1).reinforcements == 20);
    CHECK(conquest.unitCount(2, 0) == 3 && conquest.unitCount(2, 1) == 1);
    CHECK(conquest.canSpawn(1, 0) && !conquest.canSpawn(1, 1) && conquest.nearestSpawn(2, {}) == 1);
    conquest.choose(me, 1, 0);
    run(battle, conquest, 11);
    const Fighter *mine = conquest.fighterOf(me);
    CHECK(mine && mine->player && mine->body.type().name == "scout" && mine->body.place()[2] < -90);
    if (!mine)
        return;
    CHECK(conquest.characterOf(mine->id) == me);

    // Dying costs one, and it's a while before they're back.
    const int by = conquest.character(7).fighter;
    battle.hurt(*battle.fighter(mine->id), 1000, kPlain, 0, by, {0, 0, 1});
    const auto events = run(battle, conquest, 0.1f);
    CHECK(events.size() == 1 && events[0].kind == ConquestEvent::Kind::kDied && events[0].character == me);
    CHECK(events.size() == 1 && events[0].by == 7);
    CHECK(conquest.team(1).reinforcements == 19 && conquest.team(1).living == 3);
    CHECK(conquest.character(me).deaths == 1 && conquest.character(7).kills == 1);
    CHECK(!conquest.fighterOf(me));
    conquest.choose(me, 0, 0);
    run(battle, conquest, 3.5f);
    CHECK(!conquest.fighterOf(me));
    run(battle, conquest, 11);
    CHECK(conquest.fighterOf(me) != nullptr);
}

void testChangingSides(const std::filesystem::path &dir) {
    const Level level(dir);
    ClassBook book(level.catalog);
    const Battlefield field = makeField({post("one", -100, 1), post("two", 100, 2)});
    MissionSetup setup = makeSetup();
    setup.teams[1].bleeds.clear();
    setup.teams[2].bleeds.clear();
    Battle battle(book, field.world(), 1);
    Conquest conquest(battle, field, setup, 0, 1);
    const int first = conquest.addPlayer(1);
    // A choice taken back keeps them off the map.
    conquest.choose(first, 0, 0);
    conquest.withdraw(first);
    run(battle, conquest, 12);
    CHECK(!conquest.fighterOf(first) && conquest.team(1).living == 3);
    // They're one more on the other side, though all there are on the map.
    CHECK(conquest.team(2).living == 4);
    conquest.changeSides(first, 2);
    run(battle, conquest, 12);
    CHECK(!conquest.fighterOf(first));
    conquest.choose(first, 0, 1);
    run(battle, conquest, 12);
    CHECK(conquest.team(1).living == 3 && conquest.team(2).living == 5);
    CHECK(conquest.fighterOf(first) && conquest.fighterOf(first)->team == 2);
}

void testBleeding(const std::filesystem::path &dir) {
    const Level level(dir);
    ClassBook book(level.catalog);
    const MissionSetup setup = makeSetup();
    CHECK(Conquest::bleedRate(setup.teams[1], 0) == 3 && Conquest::bleedRate(setup.teams[1], 10) == 2);
    CHECK(Conquest::bleedRate(setup.teams[1], 12) == 0);
    const Battlefield field = makeField({post("one", -100, 1), post("two", 100, 2), post("three", 0, 2)});
    Battle battle(book, field.world(), 1);
    Conquest conquest(battle, field, setup, 0, 1);
    // One post is worth 10, two 20: only the first side loses, one every other second.
    run(battle, conquest, 10.2f);
    CHECK(conquest.team(1).reinforcements == 15 && conquest.team(2).reinforcements == 20);
}

void testEnd(const std::filesystem::path &dir) {
    const Level level(dir);
    ClassBook book(level.catalog);
    MissionSetup setup = makeSetup();
    for (size_t team : {1, 2})
        setup.teams[team].bleeds.clear();
    {
        // Without a post there are 20 seconds.
        const Battlefield field = makeField({post("two", 100, 2)});
        Battle battle(book, field.world(), 1);
        Conquest conquest(battle, field, setup, 0, 1);
        const auto events = run(battle, conquest, 19);
        CHECK(std::any_of(events.begin(), events.end(), [](const ConquestEvent &event) {
            return event.kind == ConquestEvent::Kind::kNoPosts && event.team == 1;
        }));
        CHECK(conquest.winner() == 0);
        run(battle, conquest, 1.2f);
        CHECK(conquest.winner() == 2);
    }
    {
        // Or nobody left to come.
        const Battlefield field = makeField({post("one", -100, 1), post("two", 100, 2)});
        setup.teams[2].reinforcements = 4;
        Battle battle(book, field.world(), 1);
        Conquest conquest(battle, field, setup, 0, 1);
        run(battle, conquest, 6);
        CHECK(conquest.team(2).living == 4);
        for (const Character &who : conquest.characters())
            if (who.team == 2)
                battle.hurt(*battle.fighter(who.fighter), 1000, kPlain, 0, -1, {0, 0, 1});
        const auto events = run(battle, conquest, 0.1f);
        CHECK(conquest.winner() == 1);
        CHECK(!events.empty() && events.back().kind == ConquestEvent::Kind::kOver && events.back().team == 1);
    }
}

void testHero(const std::filesystem::path &dir) {
    const Level level(dir);
    ClassBook book(level.catalog);
    const Battlefield field = makeField({post("one", -100, 1), post("two", 100, 2)});
    MissionSetup setup = makeSetup();
    setup.teams[1].hero = "hero";
    setup.teams[1].bringHero();
    setup.teams[1].bringHero();
    setup.teams[2].bringHero(); // it has none
    CHECK(setup.teams[1].classes.size() == 3 && setup.teams[1].classes[0].most == 2);
    CHECK(setup.teams[2].classes.size() == 2);
    Battle battle(book, field.world(), 1);
    Conquest conquest(battle, field, setup, 0, 1);
    run(battle, conquest, 6);
    const auto hero = std::find_if(conquest.characters().begin(), conquest.characters().end(),
                                   [](const Character &who) { return who.team == 1 && who.unit == 2; });
    CHECK(conquest.unitCount(1, 2) == 1);
    if (hero == conquest.characters().end() || hero->fighter < 0)
        return;
    // The one who was is so again.
    battle.hurt(*battle.fighter(hero->fighter), 1000, kPlain, 0, -1, {0, 0, 1});
    run(battle, conquest, 15);
    CHECK(hero->deaths == 1 && hero->fighter >= 0 && hero->unit == 2);
}

void testBounds(const std::filesystem::path &dir) {
    const Level level(dir);
    ClassBook book(level.catalog);
    Battlefield field = makeField({post("one", -100, 1), post("two", 100, 2)});
    CHECK(!field.isOutside({1000, 0, 0}));
    MapPath around;
    const std::array<std::array<float, 2>, 4> corners{{{-50, -150}, {-50, 150}, {50, 150}, {50, -150}}};
    for (const auto &[x, z] : corners)
        around.nodes.push_back({.place = {x, 0, z}});
    field.addBounds(around);
    CHECK(!field.isOutside({0, 0, 0}) && !field.isOutside({-49, 50, 149}));
    CHECK(field.isOutside({-51, 0, 0}) && field.isOutside({0, 0, 151}) && field.isOutside({51, 0, -100}));

    const MissionSetup setup = makeSetup();
    Battle battle(book, field.world(), 1);
    Conquest conquest(battle, field, setup, 0, 1);
    run(battle, conquest, 6);
    const Character &who = conquest.character(0);
    const auto put = [&](float x) { battle.fighter(who.fighter)->body.alight({x, 1, 0}, {}); };
    put(60);
    const auto events = run(battle, conquest, 1);
    CHECK(std::count_if(events.begin(), events.end(), [](const ConquestEvent &event) {
              return event.kind == ConquestEvent::Kind::kOutside && event.character == 0;
          }) == 1);
    CHECK(who.outside > 0.9f);
    // Coming back in time is enough.
    put(0);
    run(battle, conquest, 0.1f);
    CHECK(who.outside == 0);
    put(60);
    run(battle, conquest, 9.5f);
    CHECK(who.fighter >= 0 && who.deaths == 0);
    run(battle, conquest, 0.7f);
    CHECK(who.deaths == 1);
}

void testBonuses(const std::filesystem::path &dir) {
    CHECK(bonusNamed("Regeneration") == Bonus::kRegeneration && bonusNamed("HERO") == Bonus::kHero);
    CHECK(bonusNamed("Reinforcements") == Bonus::kReinforcements && bonusNamed("sneakAttack") == Bonus::kSneakAttack);
    CHECK(!bonusNamed("None") && !bonusNamed(""));

    const Level level(dir);
    ClassBook book(level.catalog);
    const Battlefield field = makeField({post("one", -100, 1), post("two", 100, 2)});
    MissionSetup setup = makeSetup();
    setup.teams[1].bleeds.clear();
    setup.teams[2].bleeds.clear();
    setup.teams[1].give(Bonus::kRegeneration);
    setup.teams[1].give(Bonus::kSneakAttack);
    setup.teams[2].give(Bonus::kReinforcements);
    Battle battle(book, field.world(), 1);
    Conquest conquest(battle, field, setup, 0, 1);
    run(battle, conquest, 6);
    // The enemy begins with a fifth fewer, and only once.
    CHECK(conquest.team(1).reinforcements == 20 && conquest.team(2).reinforcements == 16);
    Fighter *mine = battle.fighter(conquest.character(0).fighter);
    Fighter *theirs = battle.fighter(conquest.character(4).fighter);
    const float whole = mine->body.type().maxHealth;
    mine->body.hurt(whole / 2);
    theirs->body.hurt(whole / 2);
    run(battle, conquest, 5);
    CHECK(std::abs(mine->body.health() - whole * 0.55f) < 0.1f && theirs->body.health() == whole / 2);
    // Once fewer than a fifth are left, a tenth more come, once.
    const auto killAll = [&] {
        for (const Character &who : conquest.characters())
            if (who.team == 2 && who.fighter >= 0)
                battle.hurt(*battle.fighter(who.fighter), 1000, kPlain, 0, -1, {0, 0, 1});
    };
    int last = conquest.team(2).reinforcements;
    int came = 0;
    for (int i = 0; i < 40 && conquest.winner() == 0; ++i) {
        killAll();
        run(battle, conquest, 1);
        const int now = conquest.team(2).reinforcements;
        came += now > last;
        last = now;
    }
    CHECK(came <= 1 && conquest.team(2).isReinforced && conquest.winner() == 1);

    // Training is the player's side's, whoever has it.
    setup.teams[2].give(Bonus::kTraining);
    const auto skills = skillsOf(setup, Difficulty::kMedium, 1);
    CHECK(skills[1] == 8 && skills[2] == 14);
}

void testStatistics(const std::filesystem::path &dir) {
    const Level level(dir);
    ClassBook book(level.catalog);
    const Battlefield field = makeField({post("one", -100, 1), post("two", 100, 2)});
    MissionSetup setup = makeSetup();
    Battle battle(book, field.world(), 1);
    Conquest conquest(battle, field, setup, 0, 1);
    Statistics statistics(battle, conquest);
    const auto go = [&](float seconds) {
        for (float t = 0; t < seconds - kStep / 2; t += kStep) {
            battle.update(kStep);
            const auto events = battle.takeEvents();
            conquest.update(kStep, events);
            statistics.update(kStep, events, conquest.takeEvents());
        }
    };
    const auto fighterOf = [&](int number) { return battle.fighter(conquest.character(number).fighter); };
    const auto kill = [&](int whom, int by) {
        battle.hurt(*fighterOf(whom), 1000, kPlain, 0, conquest.character(by).fighter, {0, 0, 1});
        go(kStep);
    };
    // The first four are team 1's, the rest team 2's.
    go(6);
    Fighter &killer = *fighterOf(0);
    const float whole = killer.body.type().maxHealth;
    killer.body.hurt(whole * 0.95f);
    go(kStep);
    kill(4, 0);
    killer.body.heal(whole);
    go(6);
    kill(5, 0);
    kill(6, 0);
    kill(1, 0);
    const CharacterRecord &record = statistics.of(0);
    CHECK(record.weakKills == 1 && record.escapes == 1);
    CHECK(record.streak == 3 && record.bestStreak == 3 && record.bestSpree == 2);
    CHECK(statistics.baitOf(0) == 1 && statistics.nemesisOf(4) == 0 && statistics.nemesisOf(0) == -1);
    CHECK(conquest.character(0).points() == 2 && conquest.character(0).teamKills == 1);
    CHECK(record.longestStay > 11 && record.life == record.longestLife);
    CHECK(Statistics::favorite(record.classes) == fighterOf(0)->body.type().name);
    CHECK(Statistics::favorite(record.vehicleTimes).empty());
    kill(0, 0);
    CHECK(record.streak == 0 && record.bestStreak == 3 && record.life < record.longestLife);
    CHECK(conquest.character(0).points() == 1);
}

const test::Suite kSuite("zero.unit.conquest", {
                                                   {"bonuses", testBonuses},
                                                   {"statistics", testStatistics},
                                                   {"post", testPost},
                                                   {"waves", testWaves},
                                                   {"changing sides", testChangingSides},
                                                   {"bleeding", testBleeding},
                                                   {"end", testEnd},
                                                   {"hero", testHero},
                                                   {"bounds", testBounds},
                                               });

} // namespace
