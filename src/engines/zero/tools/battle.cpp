// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero battle: fights a mission out between the computer's
// soldiers, as fast as it goes.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/zero/battle/computer_soldiers.h"
#include "engines/zero/battle/conquest.h"
#include "engines/zero/battle/fixtures.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/render/map_scene.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/mission_script.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

namespace stdfs = std::filesystem;

constexpr float kMends = 0.3f;  // of their health a second, for who is helped
constexpr float kWears = 0.15f; // of its health a second, what the others ride,
constexpr float kWorn = 0.02f;  // down to so much
constexpr float kStep = 1.0f / 30;
constexpr float kLongest = 40 * 60;
constexpr float kReport = 60;

struct Tally {
    int deaths = 0;
    int kills = 0;
    int captures = 0;
    int lost = 0;
    int spawned = 0;
    int outside = 0;
};

struct Rides {
    int entered = 0;
    int broken = 0;
    int acted = 0; // for traps and machines
};

void report(float time, const Battle &battle, const Conquest &conquest) {
    const auto riders = std::count_if(battle.fighters().begin(), battle.fighters().end(),
                                      [](const auto &each) { return each->vehicle >= 0; });
    std::printf("  %2d:%02d ", int(time) / 60, int(time) % 60);
    for (const int team : {1, 2})
        std::printf(" %s %d left, %d on the map;", conquest.team(team).setup->name.c_str(),
                    conquest.team(team).reinforcements, conquest.team(team).living);
    std::printf(" %d riding; posts", int(riders));
    for (const CommandPost &post : conquest.posts())
        if (!post.isGone())
            std::printf(" %s:%d", post.vehicle() >= 0 ? "moving" : post.name().c_str(), post.team());
    std::printf("\n");
    std::fflush(stdout);
}

int cmdBattle(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero battle <game folder> [mission] [team to help] [seed]\n");
        return 2;
    }
    const std::string mission = argc > 3 ? fs::toLower(argv[3]) : "nab1c";
    const int helped = argc > 4 ? std::atoi(argv[4]) : 0;
    const uint32_t seed = argc > 5 ? uint32_t(std::atoi(argv[5])) : 1;
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    Battlefield field;
    MissionSetup setup;
    if (!err)
        err = swbf::readMission(catalog, mission, setup);
    size_t map = 0;
    if (!err) {
        err = Error::fail("no map for " + mission);
        for (const size_t file : mapFiles(catalog))
            if (mission.starts_with(fs::toLower(stdfs::path(catalog.files()[file]).stem().string()))) {
                map = file;
                err = field.load(catalog, file);
            }
    }
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    ClassBook book(catalog);
    Battle battle(book, field.world(), seed);
    battle.setWater(field.water());
    Conquest conquest(battle, field, setup, map, seed + 1);
    // The one helped shoots much better than the other, and mends as it goes,
    // with what it rides; what the other rides wears out.
    std::array<int, kTeams> skills = skillsOf(setup, Difficulty::kMedium, 1);
    if (helped == 1 || helped == 2) {
        skills.fill(1);
        skills[size_t(helped)] = 20;
    }
    Fixtures fixtures(battle, book, field, conquest, setup, map);
    battle.setFlyHeights(setup.minFlyHeight, setup.maxFlyHeight, setup.maxPlayerFlyHeight);
    ComputerSoldiers minds(battle, field, conquest, skills, seed + 2);
    for (const PostSetup &post : field.posts())
        if (field.isOutside(originOf(post.place)))
            err = Error::fail("the post " + post.name + " is outside the battlefield");
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const bool bounded = field.isOutside({1e5f, 0, 1e5f});
    std::printf("%s: %zu posts, %zu soldiers, %s\n", mission.c_str(), conquest.posts().size(),
                conquest.characters().size(), bounded ? "with bounds" : "without bounds");
    std::array<Tally, kTeams> tallies{};
    std::map<std::string, Rides> rides;
    float time = 0;
    for (float next = 0; time < kLongest && conquest.winner() == 0; time += kStep) {
        battle.update(kStep);
        for (const auto &fighter : battle.fighters())
            if (helped != 0 && fighter->body.health() > 0) {
                Vehicle *ridden = battle.vehicle(fighter->vehicle);
                const bool rides = ridden && ridden->alive();
                if (fighter->team == helped) {
                    fighter->body.heal(kMends * fighter->body.type().maxHealth * kStep);
                    if (rides)
                        ridden->heal(kMends * ridden->type().maxHealth * kStep);
                } else if (rides && ridden->health() > kWorn * ridden->type().maxHealth) {
                    // Never broken by that alone.
                    ridden->hurt(kWears * ridden->type().maxHealth * kStep);
                }
            }
        const std::vector<BattleEvent> events = battle.takeEvents();
        conquest.update(kStep, events);
        fixtures.update(kStep);
        for (const BattleEvent &event : events) {
            const bool acts = event.kind == BattleEvent::Kind::kVehicle && event.vehicleEvent == VehicleEvent::kAct;
            if (event.kind != BattleEvent::Kind::kEnter && event.kind != BattleEvent::Kind::kVehicleBroken && !acts)
                continue;
            const Vehicle *what = std::as_const(battle).vehicle(event.vehicle);
            Rides &tally = rides[what ? what->type().name : "gone"];
            ++(acts ? tally.acted : event.kind == BattleEvent::Kind::kEnter ? tally.entered : tally.broken);
        }
        const std::vector<ConquestEvent> news = conquest.takeEvents();
        minds.update(kStep, events, news);
        for (const ConquestEvent &event : news) {
            if (event.kind == ConquestEvent::Kind::kOutside)
                ++tallies[size_t(conquest.character(event.character).team)].outside;
            Tally &tally = tallies[size_t(event.team)];
            tally.spawned += event.kind == ConquestEvent::Kind::kSpawned;
            if (event.kind == ConquestEvent::Kind::kDied) {
                ++tally.deaths;
                if (event.by >= 0 && event.by != event.character)
                    ++tallies[size_t(conquest.character(event.by).team)].kills;
            }
            tally.captures +=
                event.kind == ConquestEvent::Kind::kPost && event.change == CommandPost::Change::kCaptured;
            tally.lost += event.kind == ConquestEvent::Kind::kPost && event.change == CommandPost::Change::kLost;
        }
        if (time >= next) {
            report(time, battle, conquest);
            next += kReport;
        }
    }
    report(time, battle, conquest);
    for (int team = 1; team < int(kTeams); ++team)
        if (const Tally &tally = tallies[size_t(team)]; tally.spawned > 0)
            std::printf("  %s: came %d times, killed %d, died %d times, took %d posts, lost %d, and left %d times\n",
                        setup.teams[size_t(team)].name.c_str(), tally.spawned, tally.kills, tally.deaths,
                        tally.captures, tally.lost, tally.outside);
    for (const auto &[name, tally] : rides)
        std::printf("  %s: got into %d times, broken %d times, set off %d times\n", name.c_str(), tally.entered,
                    tally.broken, tally.acted);
    if (conquest.winner() == 0) {
        std::printf("nobody won\n");
        return 1;
    }
    std::printf("%s won\n", setup.teams[size_t(conquest.winner())].name.c_str());
    return helped == 0 || helped == conquest.winner() ? 0 : 1;
}

const Commands kCommands("zero", {{"battle", "<game folder> [mission] [team to help] [seed]",
                                   "fight a mission out between the computer's soldiers", cmdBattle}});

} // namespace
