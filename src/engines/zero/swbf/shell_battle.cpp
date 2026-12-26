// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/text.h"
#include "engines/zero/formats/ucfb.h"
#include "engines/zero/swbf/shell_state.h"

#include <algorithm>
#include <array>
#include <memory>
#include <utility>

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

// A line of the lists of a soldier's numbers and of the awards.
ScriptValue lineOf(const std::u16string &label, const std::u16string &contents) {
    ScriptValue out = ScriptValue::table();
    out.fields = {{"labelustr", label}, {"contentsustr", contents}};
    return out;
}

std::u16string timeOf(int seconds) {
    return toUtf16(text::format("%d:%02d", seconds / 60, seconds % 60));
}

using Most = ShellBattle::Row::Most;

std::u16string timed(const Most &most) {
    std::u16string name = most.name;
    std::replace(name.begin(), name.end(), u'\n', u' ');
    return name.empty() ? name : name + u" (" + timeOf(most.count) + u")";
}

std::u16string counted(const Most &most) {
    return most.name.empty() ? most.name : most.name + u" (" + toUtf16(std::to_string(most.count)) + u")";
}

// (0x41da10)
ScriptValue personalLines(const ShellState &state, const ShellBattle::Row &row) {
    const auto number = [](int count) { return toUtf16(std::to_string(count)); };
    const std::pair<const char *, std::u16string> lines[] = {{"headshots", number(row.headShots)},
                                                             {"favclass", timed(row.unit)},
                                                             {"favweapon", timed(row.weapon)},
                                                             {"favvehicle", timed(row.vehicle)},
                                                             {"livingstreak", timeOf(row.longestLife)},
                                                             {"narrowescapes", number(row.escapes)},
                                                             {"vehiclesdestroyed", number(row.vehicles)},
                                                             {"nemesis", counted(row.nemesis)},
                                                             {"bait", counted(row.bait)}};
    ScriptValue list = ScriptValue::table();
    constexpr size_t kBlank = 3;
    list.items.assign(kBlank, lineOf({}, {}));
    for (const auto &[key, contents] : lines)
        list.items.push_back(lineOf(state.localize(std::string("ifs.stats.") + key), contents));
    return list;
}

// What an award is for: the number that's the most, and the hash of its text's key.
struct Award {
    uint32_t text;
    int ShellBattle::Row::*what;
    bool isTime = false;
};

// (0x41dee0)
const std::array<Award, 8> &awards() {
    using Row = ShellBattle::Row;
    static const std::array<Award, 8> kAwards{{{hashName("ifs.stats.tankbuster"), &Row::vehicles},
                                               {hashName("ifs.stats.killingspree"), &Row::bestSpree},
                                               {hashName("ifs.stats.camper"), &Row::longestStay, true},
                                               {hashName("ifs.stats.survivalist"), &Row::weakKills},
                                               {hashName("ifs.stats.traitor"), &Row::teamKills},
                                               {hashName("ifs.stats.publicenemy"), &Row::bestStreak},
                                               {0x1f913713, &Row::deaths}, // the name of its key isn't known
                                               {hashName("ifs.stats.deadeye"), &Row::headShots}}};
    return kAwards;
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
    ask("ScriptCB_QuitFromStats", &ShellBattle::statsDone);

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
            const std::u16string title =
                state.localize(state.teamNames[side]) + toUtf16(" : " + std::to_string(state.battle.left[side]));
            setText(findIn(screens, "ifs_teamstats", of + "List.Title"), title); // (0x41d5f0)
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
        if (number >= 0 && number < int(rows.size()))
            list = personalLines(state, rows[size_t(number)]);
        host.setGlobal("stats_listbox_contents", list);
        return {};
    });
    host.add("ScriptCB_GetAwardStats", [&host, &state, &screens](const ScriptArgs &args) -> ScriptResults {
        const int side = std::clamp(int(args.number(0)), 1, 2);
        ScriptValue list = ScriptValue::table();
        constexpr size_t kBlank = 2;
        list.items.assign(kBlank, lineOf({}, {}));
        for (size_t i = 0; i < awards().size(); ++i) {
            const Award &award = awards()[i];
            const ShellBattle::Row *best = nullptr;
            for (const ShellBattle::Row &row : state.battle.rows)
                if (row.*award.what > (best ? best->*award.what : 0))
                    best = &row;
            const auto label = state.texts.find(award.text);
            const Most won{best ? best->name : std::u16string(), best ? best->*award.what : 0};
            list.items.push_back(lineOf(label == state.texts.end() ? std::u16string() : toUtf16(label->second),
                                        award.isTime ? timed(won) : counted(won)));
            const std::string number = std::to_string(i + 1);
            InterfaceObject *icon = findIn(screens, "ifs_awardstats", "IconModels." + number + ".model");
            setModel(icon, best ? state.battle.icons[size_t(best->team - 1)] : std::string());
            if (!best)
                continue;
            if (icon)
                std::copy_n(state.battle.colors[size_t(best->team - 1)].begin(), 3, icon->color.begin());
            // They come from the winner's side of the screen.
            host.call("ifs_awardstats_seticonstartside", {(best->team == side ? 100 : 0) + int(i) + 1});
        }
        host.setGlobal("stats_listbox_contents", list);
        return {};
    });
}

} // namespace reluva::zero::swbf
