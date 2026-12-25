// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/mission.h"
#include "engines/zero/swbf/shell_state.h"

#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr int kMostMissions = 64;

std::string textOf(const ScriptValue &row, const char *name) {
    const auto it = row.fields.find(name);
    return it == row.fields.end() ? std::string() : it->second.text;
}

// The player's side in the battle to come: the maps have the attackers
// first, whichever side of the galaxy those are (0x430e00).
void setConquestSide(const ScriptHost &host, ShellState &state) {
    const ScriptValue galaxy = host.global("metagame_state");
    const ScriptValue players = host.global("metagame_state_local");
    const auto field = [](const ScriptValue &table, const char *name) {
        const auto it = table.fields.find(name);
        return it == table.fields.end() ? ScriptValue() : it->second;
    };
    const ScriptValue sides = field(players, "mJoystickTeams");
    const int own = sides.items.empty() ? 0 : int(sides.items.front().number);
    if (own != 1 && own != 2)
        return;
    const bool attacks = int(field(galaxy, "pickteam").number) == 1;
    const bool isBackwards = field(galaxy, "teamsAreBackwards").kind != ScriptValue::Kind::kNothing;
    state.side = attacks == isBackwards ? 3 - own : own;
}

} // namespace

void addMissionFunctions(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_SetMissionNames", [&state](const ScriptArgs &args) -> ScriptResults {
        if (args.count() != 2)
            return {};
        state.missions.clear();
        if (args.kind(0) == ScriptValue::Kind::kText) {
            Mission mission;
            mission.map = args.text(0);
            mission.side = state.side;
            state.missions.push_back(mission);
        } else if (args.kind(0) == ScriptValue::Kind::kTable) {
            const ScriptValue rows = args.value(0);
            for (const ScriptValue &row : rows.items) {
                Mission mission;
                mission.map = textOf(row, "Map");
                if (const auto side = row.fields.find("Side"); side != row.fields.end())
                    mission.side = int(side->second.number);
                mission.teams = {textOf(row, "Team1"), textOf(row, "Team2")};
                if (int(state.missions.size()) < kMostMissions)
                    state.missions.push_back(mission);
            }
        }
        state.randomOrder = args.isTrue(1);
        if (!state.missions.empty())
            state.side = state.missions.front().side;
        return {};
    });
    addAnswer(host, "ScriptCB_GetMaxMissionQueue", kMostMissions);
    host.add("ScriptCB_SetTeamNames", [&state](const ScriptArgs &args) -> ScriptResults {
        state.teamNames = {args.text(0), args.text(1)};
        return {};
    });
    host.add("ScriptCB_EnterMission", [&state](const ScriptArgs &) -> ScriptResults {
        state.entering = !state.missions.empty();
        return {};
    });
    host.add("ScriptCB_SetPlayerSide", [&state](const ScriptArgs &args) -> ScriptResults {
        const int side = int(args.number(0));
        if (side == 1 || side == 2)
            state.side = side;
        return {};
    });
    host.add("ScriptCB_SetSplitscreen", [&state](const ScriptArgs &args) -> ScriptResults {
        state.splitScreen = args.isTrue(0);
        return {};
    });
    host.add("ScriptCB_IsSplitscreen", [&state](const ScriptArgs &) -> ScriptResults { return {state.splitScreen}; });
    host.add("ScriptCB_QuitToWindows", [&state](const ScriptArgs &) -> ScriptResults {
        state.quitting = true;
        return {};
    });
    host.add("ScriptCB_ShouldShowLegal",
             [&state](const ScriptArgs &) -> ScriptResults { return {!std::exchange(state.legalShown, true)}; });
    // Where a campaign was, kept over a battle.
    host.add("ScriptCB_SaveSPState", [&state](const ScriptArgs &args) -> ScriptResults {
        state.campaign = {};
        if (args.isTrue(0)) {
            state.campaign = ScriptValue::table();
            state.campaign.items = {int(args.number(1)), args.isTrue(2), int(args.number(3))};
        }
        return {};
    });
    host.add("ScriptCB_IsSPStateSaved", [&state](const ScriptArgs &) -> ScriptResults {
        if (state.campaign.kind != ScriptValue::Kind::kTable)
            return {ScriptValue()};
        return state.campaign.items;
    });
    host.add("ScriptCB_GetLastBattleVictory",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.lastWinner}; });
    host.add("ScriptCB_SetLastBattleVictoryValid", [&state](const ScriptArgs &args) -> ScriptResults {
        if (!args.isTrue(0))
            state.lastWinner = -1;
        return {};
    });
    host.add("ScriptCB_AreMetagameRulesOn",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.conquestRules}; });
    host.add("ScriptCB_AreHistoricalRulesOn",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.historicalRules}; });
    const std::pair<const char *, bool ShellState::*> rules[] = {
        {"ScriptCB_SetMetagameRulesOn", &ShellState::conquestRules},
        {"ScriptCB_SetHistoricalRulesOn", &ShellState::historicalRules},
        {"ScriptCB_SetCanSwitchSides", &ShellState::canSwitchSides}};
    for (const auto &[name, rule] : rules)
        host.add(name, [&state, rule = rule](const ScriptArgs &args) -> ScriptResults {
            state.*rule = args.isTrue(0);
            return {};
        });
    // "None" is all of them gone (0x42fea0).
    host.add("ScriptCB_MetagameSetBonus", [&state](const ScriptArgs &args) -> ScriptResults {
        const float team = args.number(0);
        if (team != 1 && team != 2)
            return {};
        const auto bonus = bonusNamed(args.text(1));
        state.bonuses[size_t(team) - 1] = bonus ? uint8_t(*bonus) : 0;
        return {};
    });
    host.add("ScriptCB_SetMetagameTeams", [&host, &state](const ScriptArgs &) -> ScriptResults {
        setConquestSide(host, state);
        return {};
    });
    host.add("ScriptCB_GetQuitPlayer", [&state](const ScriptArgs &) -> ScriptResults { return {state.quitPlayer}; });
    host.add("ScriptCB_SetQuitPlayer", [&state](const ScriptArgs &args) -> ScriptResults {
        state.quitPlayer = int(args.number(0));
        return {};
    });
    host.add("ScriptCB_GetTeamName", [&state](const ScriptArgs &args) -> ScriptResults {
        const auto team = size_t(args.number(0));
        return {team == 1 || team == 2 ? state.localize(state.teamNames[team - 1]) : std::u16string()};
    });
    host.add("ScriptCB_GetConsoleCmds", [&host](const ScriptArgs &) -> ScriptResults {
        host.setGlobal("gConsoleCmdList", ScriptValue::table());
        return {};
    });
    addAnswer(host, "ScriptCB_GetPausingViewport", 0);
    // What nothing here answers to: a test's or another player's, and SetAIDifficulty,
    // which does nothing in the original either (0x646160).
    for (const char *name : {"ScriptCB_DoConsoleCmd", "ScriptCB_SetAIDifficulty", "ScriptCB_SetSunlight",
                             "ScriptCB_SetDCMap", "ScriptCB_LaunchDemo"})
        addAnswer(host, name, {});
}

} // namespace reluva::zero::swbf
