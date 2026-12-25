// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/shell_state.h"

#include <algorithm>
#include <memory>

namespace reluva::zero::swbf {

namespace {

enum class SortBy : uint8_t { kKills, kDeaths, kCaptures, kName };

constexpr const char *kLists[] = {"teamstats_listbox_contentsL", "teamstats_listbox_contentsR"};
constexpr InterfaceColor kOwnColor{223, 223, 32, 255};    // 0x7067e8
constexpr InterfaceColor kOtherColor{128, 128, 128, 255}; // 0x7067c8

InterfaceObject *findIn(const InterfaceScreens &screens, const std::string &screen, const std::string &path) {
    InterfaceObject *object = screens.find(screen);
    for (size_t at = 0; object && at < path.size();) {
        const size_t dot = std::min(path.find('.', at), path.size());
        object = object->find(path.substr(at, dot - at));
        at = dot + 1;
    }
    return object;
}

void setText(InterfaceObject *object, const std::u16string &text) {
    if (auto *there = dynamic_cast<InterfaceText *>(object))
        there->text = text;
}

void setModel(InterfaceObject *object, const std::string &model) {
    if (auto *there = dynamic_cast<InterfaceModel *>(object))
        there->model = model;
}

// A team's soldiers, the best first.
std::vector<ShellBattle::Row> rowsOf(const ShellState &state, int team, SortBy by) {
    std::vector<ShellBattle::Row> rows;
    std::copy_if(state.battle.rows.begin(), state.battle.rows.end(), std::back_inserter(rows),
                 [team](const ShellBattle::Row &row) { return row.team == team; });
    std::stable_sort(rows.begin(), rows.end(), [by](const ShellBattle::Row &a, const ShellBattle::Row &b) {
        switch (by) {
        case SortBy::kKills:
            return a.kills > b.kills;
        case SortBy::kDeaths:
            return a.deaths > b.deaths;
        case SortBy::kCaptures:
            return a.captures > b.captures;
        case SortBy::kName:
            break;
        }
        return a.name < b.name;
    });
    return rows;
}

ScriptValue listed(const ShellBattle::Row &row) {
    const InterfaceColor &color = row.player ? kOwnColor : kOtherColor;
    ScriptValue out = ScriptValue::table();
    out.fields = {{"labelustr", row.name},
                  {"val1str", std::to_string(row.kills)},
                  {"val2str", std::to_string(row.deaths)},
                  {"val3str", std::to_string(row.captures)},
                  {"ColorR", int(color[0])},
                  {"ColorG", int(color[1])},
                  {"ColorB", int(color[2])}};
    return out;
}

ScriptValue stated(const ShellState &state, const char *key, int count) {
    ScriptValue out = ScriptValue::table();
    out.fields = {{"labelustr", state.localize(key)}, {"contentsstr", std::to_string(count)}};
    return out;
}

} // namespace

void addBattleFunctions(ScriptHost &host, ShellState &state, InterfaceScreens &screens) {
    for (const char *name : {"ScriptCB_GetShellActive", "ScriptCB_IsInShell"})
        host.add(name, [&state](const ScriptArgs &) -> ScriptResults { return {!state.battle.on}; });
    const auto ask = [&host, &state](const char *name, bool ShellBattle::*what) {
        host.add(name, [&state, what](const ScriptArgs &) -> ScriptResults {
            state.battle.*what = true;
            return {};
        });
    };
    ask("ScriptCB_Unpause", &ShellBattle::resuming);
    ask("ScriptCB_PlayerSuicide", &ShellBattle::dying);
    ask("ScriptCB_RestartMission", &ShellBattle::restarting);
    ask("ScriptCB_QuitToShell", &ShellBattle::leaving);
    ask("ScriptCB_QuitFromStats", &ShellBattle::leaving);

    host.add("ScriptCB_ClientGotStats",
             [&state](const ScriptArgs &) -> ScriptResults { return {!state.battle.rows.empty()}; });
    const auto sort = std::make_shared<SortBy>(SortBy::kKills);
    host.add("ScriptCB_SetTeamStatsSortMode", [sort](const ScriptArgs &args) -> ScriptResults {
        *sort = SortBy(std::clamp(int(args.number(0)), 0, int(SortBy::kName)));
        return {};
    });
    // Fills a side's list, and says which of it is the player, from 0 (0x41d050).
    host.add("ScriptCB_GetTeamstats", [&host, &state, sort](const ScriptArgs &args) -> ScriptResults {
        const int side = std::clamp(int(args.number(0)), 0, 1);
        const std::vector<ShellBattle::Row> rows = rowsOf(state, side + 1, *sort);
        ScriptValue list = ScriptValue::table();
        int player = -1;
        for (size_t i = 0; i < rows.size(); ++i) {
            list.items.push_back(listed(rows[i]));
            if (rows[i].player)
                player = int(i);
        }
        host.setGlobal(kLists[side], list);
        return {player};
    });
    host.add("ScriptCB_TeamStatsValidatePos", [&state, sort](const ScriptArgs &args) -> ScriptResults {
        const int side = std::clamp(int(args.number(0)), 0, 1);
        return {std::clamp(int(args.number(1)), 1, std::max(1, int(rowsOf(state, side + 1, *sort).size())))};
    });
    host.add("ScriptCB_TeamStatsSetTitles", [&state, &screens](const ScriptArgs &) -> ScriptResults {
        for (const size_t side : {0u, 1u}) {
            const std::string of = side == 0 ? "Left" : "Right";
            setText(findIn(screens, "ifs_teamstats", of + "List.Title"), state.localize(state.teamNames[side]));
            setModel(findIn(screens, "ifs_teamstats", of + "Model"), state.battle.icons[side]);
        }
        return {};
    });
    host.add("ScriptCB_PersonalStatsSetTitles", [&state, &screens](const ScriptArgs &args) -> ScriptResults {
        const auto side = size_t(std::clamp(int(args.number(1)), 1, 2) - 1);
        setModel(findIn(screens, "ifs_personalstats", "IconModel"), state.battle.icons[side]);
        return {};
    });
    host.add("ScriptCB_GetPersonalStats", [&host, &state, sort](const ScriptArgs &args) -> ScriptResults {
        const std::vector<ShellBattle::Row> rows = rowsOf(state, int(args.number(0)), *sort);
        const int number = int(args.number(1)) - 1;
        ScriptValue list = ScriptValue::table();
        if (number >= 0 && number < int(rows.size())) {
            const ShellBattle::Row &row = rows[size_t(number)];
            list.items = {stated(state, "ifs.stats.kills", row.kills), stated(state, "ifs.stats.deaths", row.deaths)};
        }
        host.setGlobal("stats_listbox_contents", list);
        return {};
    });
    host.add("ScriptCB_GetAwardStats", [&host](const ScriptArgs &) -> ScriptResults {
        host.setGlobal("stats_listbox_contents", ScriptValue::table());
        return {};
    });
}

} // namespace reluva::zero::swbf
