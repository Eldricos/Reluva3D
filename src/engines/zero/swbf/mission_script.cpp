// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/mission_script.h"

#include "common/fs.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace reluva::zero {

Side sideOf(const std::string &name) {
    const std::string wanted = fs::toLower(name);
    if (wanted == "alliance")
        return Side::kAlliance;
    if (wanted == "empire")
        return Side::kEmpire;
    if (wanted == "republic")
        return Side::kRepublic;
    if (wanted == "cis")
        return Side::kCis;
    return wanted == "locals" ? Side::kLocals : Side::kNone;
}

} // namespace reluva::zero

namespace reluva::zero::swbf {

namespace {

constexpr const char *kStart = "ScriptInit";

// Those that change nothing here: how much memory to keep for things, and
// what isn't in a battle yet.
constexpr const char *kUnused[] = {"SetMemoryPoolSize",
                                   "SetModelMemory",
                                   "SetLevelModelMem",
                                   "ClearWalkers",
                                   "AddWalkerType",
                                   "SetUrbanEnvironment",
                                   "SetDenseEnvironment",
                                   "SetMinPlayerFlyHeight",
                                   "SetNumBirdTypes",
                                   "SetNumFishTypes",
                                   "SetFishType",
                                   "SetStayInTurrets",
                                   "SetAIFormationRadius",
                                   "SetAllowBlindJetJumps",
                                   "SetStationaryWaitTime",
                                   "SetCarrierClass",
                                   "SetPlanetaryBonusVoiceOver",
                                   "ActivateBonus"};

class SetupFunctions {
public:
    SetupFunctions(ScriptHost &host, MissionSetup &setup) : _host(host), _setup(setup) {}

    void add() {
        addTeams();
        addNumbers();
        addSounds();
        for (const char *name : kUnused)
            _host.add(name, [](const ScriptArgs &) -> ScriptResults { return {}; });
    }

private:
    // One whose first argument is a team.
    template<typename Function>
    void addTeam(const std::string &name, Function function) {
        _host.add(name, [setup = &_setup, function](const ScriptArgs &args) -> ScriptResults {
            const float team = args.number(0, -1);
            if (team >= 0 && team < float(kTeams))
                function(setup->teams[size_t(team)], args);
            return {};
        });
    }
    template<typename Function>
    void addPlain(const std::string &name, Function function) {
        _host.add(name, [setup = &_setup, function](const ScriptArgs &args) -> ScriptResults {
            function(*setup, args);
            return {};
        });
    }

    void addTeams() {
        addTeam("SetTeamName", [](TeamSetup &team, const ScriptArgs &args) {
            team.name = args.text(1);
            team.side = sideOf(team.name);
        });
        addTeam("SetTeamIcon", [](TeamSetup &team, const ScriptArgs &args) { team.icon = args.text(1); });
        addTeam("SetTeamAggressiveness",
                [](TeamSetup &team, const ScriptArgs &args) { team.aggressiveness = args.number(1, 1); });
        addTeam("SetUnitCount", [](TeamSetup &team, const ScriptArgs &args) { team.units = int(args.number(1)); });
        addTeam("SetReinforcementCount",
                [](TeamSetup &team, const ScriptArgs &args) { team.reinforcements = int(args.number(1)); });
        addTeam("AddUnitClass", [](TeamSetup &team, const ScriptArgs &args) {
            team.classes.push_back({args.text(1), int(args.number(2))});
        });
        addTeam("SetHeroClass", [](TeamSetup &team, const ScriptArgs &args) { team.hero = args.text(1); });
        // The other bonuses are only given in Galactic Conquest, not by a mission's script.
        addTeam("ActivateBonus", [](TeamSetup &team, const ScriptArgs &args) {
            team.heroComes = team.heroComes || fs::toLower(args.text(1)) == "hero";
        });
        addTeam("AddBleedThreshold", [](TeamSetup &team, const ScriptArgs &args) {
            team.bleeds.push_back({int(args.number(1)), args.number(2)});
        });
        addTeam("AddMissionObjective", [](TeamSetup &team, const ScriptArgs &args) {
            team.objectives.emplace_back(args.text(1), args.text(2));
        });
        const std::pair<const char *, Relation> relations[] = {{"SetTeamAsEnemy", Relation::kEnemy},
                                                               {"SetTeamAsNeutral", Relation::kNeutral},
                                                               {"SetTeamAsFriend", Relation::kFriend}};
        for (const auto &[name, relation] : relations)
            addTeam(name, [relation = relation](TeamSetup &team, const ScriptArgs &args) {
                const float other = args.number(1, -1);
                if (other >= 0 && other < float(kTeams))
                    team.relations[size_t(other)] = relation;
            });
    }

    void addNumbers() {
        addPlain("SetAttackingTeam",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.attacker = int(args.number(0)); });
        addPlain("SetBirdType", [](MissionSetup &setup, const ScriptArgs &args) {
            setup.birdSize = args.number(1, 1);
            setup.birds = args.text(2);
        });
        addPlain("SetBirdFlockMinHeight",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.birdsLowest = args.number(0); });
        addPlain("SetHistorical", [](MissionSetup &setup, const ScriptArgs &) { setup.historical = true; });
        addPlain("SetMaxFlyHeight",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.maxFlyHeight = args.number(0); });
        addPlain("SetMaxPlayerFlyHeight",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.maxPlayerFlyHeight = args.number(0); });
        addPlain("SetMinFlyHeight",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.minFlyHeight = args.number(0); });
        addPlain("SetAIVehicleNotifyRadius",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.vehicleReach = args.number(0); });
        addPlain("SetStayInTurrets", [](MissionSetup &setup, const ScriptArgs &args) {
            constexpr float kAnywhere = 10000; // (0x4267b0)
            setup.staysInGuns = args.number(0) != 0;
            if (setup.staysInGuns)
                setup.vehicleReach = kAnywhere;
        });
        addPlain("SetSpawnDelay", [](MissionSetup &setup, const ScriptArgs &args) {
            setup.spawnPeriod = std::max(args.number(0), 0.1f);
            setup.spawnStep = std::clamp(args.number(1), 0.01f, setup.spawnPeriod);
        });
        addPlain("SetAttackerSnipeRange",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.attackerSnipeRange = args.number(0); });
        addPlain("SetDefenderSnipeRange",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.defenderSnipeRange = args.number(0); });
        addPlain("AddDeathRegion",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.deathRegions.push_back(args.text(0)); });
        const char *levels[] = {"Easy", "Medium", "Hard"};
        for (size_t i = 0; i < std::size(levels); ++i) {
            addPlain(std::string("SetPlayerTeamDifficulty") + levels[i],
                     [i](MissionSetup &setup, const ScriptArgs &args) { setup.playerSkill[i] += int(args.number(0)); });
            addPlain(std::string("SetEnemyTeamDifficulty") + levels[i],
                     [i](MissionSetup &setup, const ScriptArgs &args) { setup.enemySkill[i] += int(args.number(0)); });
        }
        addPlain("AddCameraShot", [](MissionSetup &setup, const ScriptArgs &args) {
            CameraShot shot;
            for (int i = 0; i < 4; ++i)
                shot.turn[size_t(i)] = args.number(i);
            for (int i = 0; i < 3; ++i)
                shot.place[size_t(i)] = args.number(4 + i);
            setup.cameras.push_back(shot);
        });
        for (const char *name : {"ReadDataFile", "ReadDataFileInGame"})
            addPlain(name, [](MissionSetup &setup, const ScriptArgs &args) { setup.files.push_back(args.text(0)); });
    }

    void addSounds() {
        addPlain("OpenAudioStream", [](MissionSetup &setup, const ScriptArgs &args) {
            setup.streams.emplace_back(args.text(0), args.text(1));
        });
        addPlain("SetSoundEffect",
                 [](MissionSetup &setup, const ScriptArgs &args) { setup.sounds[args.text(0)] = args.text(1); });
        addTeam("SetAmbientMusic", [](TeamSetup &team, const ScriptArgs &args) {
            team.music.push_back({args.text(2), args.number(1), args.isTrue(4), int(args.number(3))});
        });
        addTeam("SetVictoryMusic", [](TeamSetup &team, const ScriptArgs &args) { team.victoryMusic = args.text(1); });
        addTeam("SetDefeatMusic", [](TeamSetup &team, const ScriptArgs &args) { team.defeatMusic = args.text(1); });
        addTeam("SetOutOfBoundsVoiceOver",
                [](TeamSetup &team, const ScriptArgs &args) { team.outOfBoundsVoice = args.text(1); });
        addTeam("SetBleedingVoiceOver", [](TeamSetup &team, const ScriptArgs &args) {
            const float other = args.number(1, -1);
            if (other >= 0 && other < float(kTeams))
                team.bleedingVoices[size_t(other)] = args.text(2);
        });
        addTeam("SetLowReinforcementsVoiceOver", [](TeamSetup &team, const ScriptArgs &args) {
            const float other = args.number(1, -1);
            if (other >= 0 && other < float(kTeams))
                team.lowVoices[size_t(other)] = {args.text(2), args.number(3), args.isTrue(4), 0};
        });
    }

    ScriptHost &_host;
    MissionSetup &_setup;
};

} // namespace

void addSetupFunctions(ScriptHost &host, MissionSetup &setup) {
    // Each team is every other's enemy until it's said not to be, but for 0 (0x4fddf0).
    for (size_t team = 1; team < kTeams; ++team) {
        setup.teams[team].relations.fill(Relation::kEnemy);
        setup.teams[team].relations[team] = Relation::kFriend;
    }
    // Locals never run out (0x4fc07e).
    for (size_t team = 3; team < kTeams; ++team)
        setup.teams[team].reinforcements = std::numeric_limits<int>::max();
    SetupFunctions(host, setup).add();
}

Error readMission(const Catalog &catalog, const std::string &name, MissionSetup &out) {
    out = {};
    const CatalogEntry *entry = catalog.find(tag("scr_"), name, 0);
    if (!entry)
        return Error::fail("there's no mission " + name);
    LoadedChunk chunk;
    if (Error err = catalog.load(*entry, chunk))
        return err;
    ScriptHost host;
    addSetupFunctions(host, out);
    if (Error err = host.run(chunk.chunk()))
        return err;
    if (!host.call(kStart))
        return Error::fail(name + ": " + (host.problems().empty() ? "it sets nothing up" : *host.problems().begin()));
    for (TeamSetup &team : out.teams)
        if (team.heroComes)
            team.bringHero();
    for (TeamSetup &team : out.teams)
        std::stable_sort(team.bleeds.begin(), team.bleeds.end(),
                         [](const TeamSetup::Bleed &a, const TeamSetup::Bleed &b) { return a.value < b.value; });
    return Error::success();
}

} // namespace reluva::zero::swbf
