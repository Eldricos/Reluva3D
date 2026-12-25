// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/shell_state.h"

#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr int kMostMissions = 64;

std::string textOf(const ScriptValue &row, const char *name) {
    const auto it = row.fields.find(name);
    return it == row.fields.end() ? std::string() : it->second.text;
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
    host.add("ScriptCB_GetLastBattleVictory", [&state](const ScriptArgs &) -> ScriptResults {
        return {!state.battleKnown ? -1 : state.battleWon ? 1 : 2};
    });
    host.add("ScriptCB_SetLastBattleVictoryValid", [&state](const ScriptArgs &args) -> ScriptResults {
        state.battleKnown = args.isTrue(0);
        return {};
    });
    host.add("ScriptCB_AreMetagameRulesOn",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.conquestRules}; });
    host.add("ScriptCB_SetMetagameRulesOn", [&state](const ScriptArgs &args) -> ScriptResults {
        state.conquestRules = args.isTrue(0);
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
    addAnswer(host, "ScriptCB_GetShellActive", 1);
    addAnswer(host, "ScriptCB_IsInShell", 1);
    // What a battle takes from the menus: for when there are battles.
    for (const char *name : {"ScriptCB_DoConsoleCmd",
                             "ScriptCB_PlayerSuicide",
                             "ScriptCB_QuitFromStats",
                             "ScriptCB_QuitToShell",
                             "ScriptCB_RestartMission",
                             "ScriptCB_SetAIDifficulty",
                             "ScriptCB_SetSunlight",
                             "ScriptCB_Unpause",
                             "ScriptCB_ClientGotStats",
                             "ScriptCB_GetAwardStats",
                             "ScriptCB_GetPersonalStats",
                             "ScriptCB_GetTeamstats",
                             "ScriptCB_PersonalStatsSetTitles",
                             "ScriptCB_SetTeamStatsSortMode",
                             "ScriptCB_TeamStatsSetTitles",
                             "ScriptCB_TeamStatsValidatePos",
                             "ScriptCB_SetMetagameTeams",
                             "ScriptCB_MetagameSetBonus",
                             "ScriptCB_SetHistoricalRulesOn",
                             "ScriptCB_SetCanSwitchSides",
                             "ScriptCB_SetDCMap",
                             "ScriptCB_LaunchDemo"})
        addAnswer(host, name, {});
}

} // namespace reluva::zero::swbf
