// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/text.h"
#include "engines/zero/swbf/shell_state.h"

#include <algorithm>
#include <string_view>
#include <utility>

namespace reluva::zero::swbf {

namespace {

constexpr const char *kSessionScreen = "ifs_mp_sessionlist";
constexpr const char *kSessionRows = "mpsessionlist_listbox_contents";
constexpr const char *kPlayerScreen = "ifs_mp_lobby";
constexpr const char *kPlayerRows = "ifs_mp_lobby_listbox_contents";
constexpr const char *kService = "Reluva"; // what lists sessions on the Internet
constexpr int kMostBars = 5;               // of how good a connection is

// The characters of names on the network, in the on-screen keyboard's order (0x6d4a38).
constexpr std::string_view kNameCharacters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
                                             "[]\\`_^{|}-";

void addErrors(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_GetError",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.error, state.errorText}; });
    // The latest is told once.
    host.add("ScriptCB_GetLatestError", [&state](const ScriptArgs &) -> ScriptResults {
        if (state.errorTold == state.error)
            return {0, std::u16string()};
        state.errorTold = state.error;
        return {state.error, state.errorText};
    });
    host.add("ScriptCB_ClearError", [&state](const ScriptArgs &) -> ScriptResults {
        state.error = state.errorTold = 0;
        state.errorText.clear();
        return {};
    });
}

std::string ownName(const ShellState &state) {
    return toUtf8(state.players[0].name);
}

void fail(ShellState &state, SessionProblem problem) {
    state.error = kNoticeError;
    state.errorTold = 0;
    state.errorText = textOf(state, problem);
}

const Session *sessionOf(const ShellState &state) {
    return state.net.network ? state.net.network->session() : nullptr;
}

std::vector<Network::Found> sorted(std::vector<Network::Found> found, int by, bool down) {
    using Found = Network::Found;
    std::stable_sort(found.begin(), found.end(), [](const Found &a, const Found &b) { return a.info.id < b.info.id; });
    std::stable_sort(found.begin(), found.end(), [by, down](const Found &x, const Found &y) {
        const Found &a = down ? y : x;
        const Found &b = down ? x : y;
        switch (by) {
        case 2:
            return a.info.name < b.info.name;
        case 3:
            return int(a.info.dedicated) > int(b.info.dedicated);
        case 4:
            return uint32_t(a.ping) < uint32_t(b.ping); // those not known last
        default:
            return a.info.people > b.info.people;
        }
    });
    return found;
}

ScriptValue listed(const Network::Found &found, size_t number) {
    const SessionInfo &info = found.info;
    ScriptValue out = ScriptValue::table();
    out.fields = {{"mapname", info.map},
                  {"namestr", info.name},
                  {"numplayers", text::format("%d/%d", int(info.people), int(info.rules.most))},
                  {"reinforcements", "100%"},
                  {"teamdamage", info.rules.teamDamage},
                  {"numAIUnits", int(info.rules.computers)},
                  {"heroes", info.rules.heroes},
                  {"autoteams", info.rules.autoAssign},
                  {"servertype", info.dedicated ? 2 : 1},
                  {"pingvalue", std::max(0, found.ping)},
                  {"sessionIdx", int(number)},
                  {"lockedgame", info.locked}};
    return out;
}

// Which of a list's rows is chosen, from 0; -1 for none.
int chosenIn(const ScriptHost &host, const char *layout) {
    const ScriptValue table = host.global(layout);
    const auto chosen = table.fields.find("SelectedIdx");
    return chosen == table.fields.end() || chosen->second.kind != ScriptValue::Kind::kNumber
               ? -1
               : int(chosen->second.number) - 1;
}

// Fills a screen's list, and has it draw it once the script that asked is done.
void showRows(ScriptHost &host, ShellState &state, const char *screen, const char *rows, const ScriptValue &list) {
    host.setGlobal(rows, list);
    state.soon.emplace_back([&host, screen] { host.callIn(screen, "RepaintListbox"); });
}

void listSessions(ScriptHost &host, ShellState &state, bool again) {
    ShellNetwork &net = state.net;
    std::vector<Network::Found> found = net.network ? net.network->found() : std::vector<Network::Found>();
    found = sorted(std::move(found), net.sortBy, net.sortDown);
    const bool isSame = std::equal(found.begin(), found.end(), net.found.begin(), net.found.end(),
                                   [](const Network::Found &a, const Network::Found &b) {
                                       return a.info.id == b.info.id && a.ping == b.ping &&
                                              a.info.people == b.info.people && a.info.map == b.info.map;
                                   });
    if (isSame && !again)
        return;
    net.found = std::move(found);
    ScriptValue rows = ScriptValue::table();
    for (size_t i = 0; i < net.found.size(); ++i)
        rows.items.push_back(listed(net.found[i], i));
    showRows(host, state, kSessionScreen, kSessionRows, rows);
}

void addSearching(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_SetConnectType", [&state](const ScriptArgs &args) -> ScriptResults {
        const std::string way = args.text(0);
        state.net.way = way == "wan"      ? ShellNetwork::Way::kInternet
                        : way == "direct" ? ShellNetwork::Way::kDirect
                                          : ShellNetwork::Way::kNearby;
        return {};
    });
    host.add("ScriptCB_GetConnectType", [&state](const ScriptArgs &) -> ScriptResults {
        return {state.net.way == ShellNetwork::Way::kInternet ? kService
                : state.net.way == ShellNetwork::Way::kDirect ? "Direct"
                                                              : "LAN"};
    });
    // Anything but the original's own service, whose screens ask for an account.
    addAnswer(host, "ScriptCB_GetOnlineService", kService);
    host.add("ScriptCB_BeginSessionList", [&host, &state](const ScriptArgs &) -> ScriptResults {
        ShellNetwork &net = state.net;
        if (!net.network)
            return {};
        const bool onInternet = net.way == ShellNetwork::Way::kInternet;
        net.network->look(onInternet);
        if (onInternet && !net.network->hasMeetingServer()) {
            state.error = kNoticeError;
            state.errorTold = 0;
            state.errorText = u"Games on the Internet are listed at a meeting server: set one in the game's options "
                              u"in the launcher, or join by an IP address.";
        }
        listSessions(host, state, true);
        return {};
    });
    host.add("ScriptCB_UpdateSessionList", [&host, &state](const ScriptArgs &) -> ScriptResults {
        listSessions(host, state, false);
        return {};
    });
    host.add("ScriptCB_GetSessionList", [&host, &state](const ScriptArgs &) -> ScriptResults {
        listSessions(host, state, true);
        return {};
    });
    host.add("ScriptCB_CancelSessionList", [&host, &state](const ScriptArgs &) -> ScriptResults {
        if (state.net.network)
            state.net.network->stopLooking();
        state.net.found.clear();
        host.setGlobal(kSessionRows, ScriptValue::table());
        return {};
    });
    host.add("ScriptCB_IsSessionReady",
             [&state](const ScriptArgs &) -> ScriptResults { return {!state.net.found.empty()}; });
    host.add("ScriptCB_GetSessionSortMode",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.net.sortBy}; });
    host.add("ScriptCB_SetSessionSortMode", [&state](const ScriptArgs &args) -> ScriptResults {
        state.net.sortBy = std::clamp(int(args.number(0)), 1, 4);
        return {};
    });
    host.add("ScriptCB_GetSortOrder", [&state](const ScriptArgs &) -> ScriptResults { return {!state.net.sortDown}; });
    host.add("ScriptCB_SetSortOrder", [&state](const ScriptArgs &args) -> ScriptResults {
        state.net.sortDown = !args.isTrue(0);
        return {};
    });
}

void addJoining(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_BeginJoin", [&host, &state](const ScriptArgs &args) -> ScriptResults {
        ShellNetwork &net = state.net;
        const int chosen = chosenIn(host, "mpsessionlist_listbox_layout");
        net.hosting = false;
        if (!net.network || chosen < 0 || chosen >= int(net.found.size()) ||
            !net.network->join(net.found[size_t(chosen)], ownName(state), args.text(0)))
            fail(state, SessionProblem::kNotFound);
        return {};
    });
    host.add("ScriptCB_BeginJoinIP", [&state](const ScriptArgs &args) -> ScriptResults {
        ShellNetwork &net = state.net;
        net.hosting = false;
        if (net.network)
            net.network->join(args.text(0), ownName(state), args.text(1));
        return {};
    });
    // How far joining is: done is 1, and failed -1.
    for (const bool byAddress : {false, true})
        host.add(byAddress ? "ScriptCB_IsQuickmatchDone" : "ScriptCB_IsJoinDone",
                 [&state, byAddress](const ScriptArgs &) -> ScriptResults {
                     const Session *session = sessionOf(state);
                     if (!session)
                         return {-1};
                     if (session->problem() == SessionProblem::kNone)
                         return {session->seat() >= 0 && session->battle() ? 1 : 0};
                     // That screen says itself that nothing's there.
                     if (!byAddress || session->problem() != SessionProblem::kNotFound)
                         fail(state, session->problem());
                     state.net.network->leave();
                     return {-1};
                 });
    for (const char *name : {"ScriptCB_LaunchJoin", "ScriptCB_LaunchQuickmatch"})
        host.add(name, [&state](const ScriptArgs &) -> ScriptResults {
            state.net.inGame = true;
            return {};
        });
    for (const char *name : {"ScriptCB_CancelJoin", "ScriptCB_CancelQuickmatch"})
        host.add(name, [&state](const ScriptArgs &) -> ScriptResults {
            if (state.net.network && !state.battle.on)
                state.net.network->leave();
            return {};
        });
    host.add("ScriptCB_SetInNetGame", [&state](const ScriptArgs &args) -> ScriptResults {
        state.net.inGame = args.isTrue(0);
        if (state.net.network && !state.net.inGame && !state.battle.on)
            state.net.network->leave();
        return {};
    });
    for (const char *name : {"ScriptCB_InNetGame", "ScriptCB_InNetSession"})
        host.add(name, [&state](const ScriptArgs &) -> ScriptResults {
            return {state.battle.on ? sessionOf(state) != nullptr : state.net.inGame};
        });
    host.add("ScriptCB_InMultiplayer", [&state](const ScriptArgs &) -> ScriptResults { return {state.net.wasInGame}; });
    host.add("ScriptCB_CloseNetShell", [&state](const ScriptArgs &) -> ScriptResults {
        state.net.wasInGame = false;
        return {};
    });
}

void addHosting(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_SetAmHost", [&state](const ScriptArgs &args) -> ScriptResults {
        state.net.hosting = args.isTrue(0);
        return {};
    });
    host.add("ScriptCB_GetAmHost", [&state](const ScriptArgs &) -> ScriptResults {
        const Session *session = sessionOf(state);
        return {session ? session->isHost() : state.net.hosting};
    });
    host.add("ScriptCB_SetDedicated", [&state](const ScriptArgs &args) -> ScriptResults {
        state.net.dedicated = args.isTrue(0);
        return {};
    });
    host.add("ScriptCB_IsDedicated", [&state](const ScriptArgs &) -> ScriptResults {
        const Session *session = sessionOf(state);
        return {session && session->isHost() && session->info().dedicated};
    });
    host.add("ScriptCB_SetGameName", [&state](const ScriptArgs &args) -> ScriptResults {
        state.net.gameName = args.text(0);
        return {};
    });
    host.add("ScriptCB_GetNetGameDefaults", [&state](const ScriptArgs &) -> ScriptResults {
        const SessionRules &rules = state.net.rules;
        constexpr int kMostComputers = 32;
        constexpr int kAim = 100; // help with aiming, which isn't in the PC version
        return {int(rules.most),       int(kMostPeople),           int(rules.computers),
                kMostComputers,        rules.teamDamage ? 100 : 0, kAim,
                rules.showNames,       rules.autoAssign,           int(rules.startCount),
                state.player().heroes, state.player().difficulty,  int(kMostPeople),
                kMostComputers};
    });
    host.add("ScriptCB_SetNetGameDefaults", [&state](const ScriptArgs &args) -> ScriptResults {
        SessionRules &rules = state.net.rules;
        const auto count = [&args](int i, int least, int most) {
            return uint8_t(std::clamp(int(args.number(i)), least, most));
        };
        rules.most = count(0, 2, int(kMostPeople));
        rules.computers = count(1, 0, 32);
        rules.teamDamage = args.number(2) >= 1;
        rules.showNames = args.isTrue(5);
        rules.autoAssign = args.isTrue(6);
        rules.startCount = count(7, 0, int(rules.most));
        rules.heroes = args.isTrue(8);
        rules.difficulty = count(9, 1, 3);
        state.net.password = args.text(10);
        return {};
    });
    host.add("ScriptCB_GetAutoAssignTeams",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.net.rules.autoAssign}; });
    host.add("ScriptCB_BeginLobby", [&state](const ScriptArgs &) -> ScriptResults {
        ShellNetwork &net = state.net;
        if (state.battle.on || !net.hosting || !net.network || net.network->hosted())
            return {};
        HostSession::Setup setup;
        setup.info.name = net.gameName.empty() ? ownName(state) : net.gameName;
        setup.info.map = state.missions.empty() ? std::string() : state.missions.front().map;
        setup.info.rules = net.rules;
        setup.password = net.password;
        setup.player = net.dedicated ? std::string() : ownName(state);
        setup.rate = state.players[0].turnsPerSecond;
        if (!net.network->host(std::move(setup), net.way != ShellNetwork::Way::kNearby)) {
            state.error = kNoticeError;
            state.errorTold = 0;
            state.errorText = u"This computer has no network.";
        }
        return {};
    });
    host.add("ScriptCB_LaunchLobby", [&state](const ScriptArgs &) -> ScriptResults {
        const Session *session = sessionOf(state);
        state.entering = session && (session->isHost() ? !state.missions.empty() : session->battle().has_value());
        return {};
    });
    host.add("ScriptCB_CancelLobby", [&state](const ScriptArgs &) -> ScriptResults {
        if (state.net.network && !state.battle.on && !state.entering)
            state.net.network->leave();
        return {};
    });
}

// Who's in the session, with the battle's own numbers.
ScriptValue playerRows(const ShellState &state) {
    ScriptValue rows = ScriptValue::table();
    for (const ShellNetwork::Player &player : state.net.players) {
        constexpr int kBarEach = 80; // milliseconds
        ScriptValue row = ScriptValue::table();
        const InterfaceColor color = player.team == 1 || player.team == 2 ? state.net.colors[size_t(player.team) - 1]
                                                                          : InterfaceColor{255, 255, 255, 255};
        row.fields = {{"namestr", player.name},
                      {"iTeam", player.team == 2 ? 1 : 0},
                      {"pingstr", std::to_string(player.ping)},
                      {"killsstr", std::to_string(player.kills)},
                      {"iQOS", std::max(1, kMostBars - player.ping / kBarEach)},
                      {"bIsLocal", player.own},
                      {"ColorR", int(color[0])},
                      {"ColorG", int(color[1])},
                      {"ColorB", int(color[2])}};
        rows.items.push_back(std::move(row));
    }
    return rows;
}

void addPlayers(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_UpdateLobby", [&host, &state](const ScriptArgs &) -> ScriptResults {
        if (state.battle.on)
            showRows(host, state, kPlayerScreen, kPlayerRows, playerRows(state));
        return {};
    });
    const auto find = [&state](const std::string &name) {
        const auto &players = state.net.players;
        const auto it =
            std::find_if(players.begin(), players.end(), [&](const auto &player) { return player.name == name; });
        return it == players.end() ? nullptr : &*it;
    };
    // Whether it's the player, a friend, and one who can be sent away.
    host.add("ScriptCB_GetLobbyPlayerFlags", [find](const ScriptArgs &args) -> ScriptResults {
        const ShellNetwork::Player *player = find(args.text(0));
        return {player && player->own, false, player && !player->own};
    });
    host.add("ScriptCB_LobbyAction", [&state, find](const ScriptArgs &args) -> ScriptResults {
        const ShellNetwork::Player *player = find(args.text(0));
        if (player && state.net.network && state.net.network->session() && args.text(1) == "boot")
            state.net.network->session()->boot(player->seat);
        return {};
    });
    host.add("ScriptCB_GetLobbyPlayerCount",
             [&state](const ScriptArgs &) -> ScriptResults { return {int(state.net.players.size())}; });
    host.add("ScriptCB_SkipToPlayerList",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.net.listOnly}; });
    host.add("ScriptCB_CheckPlayerListDone",
             [&state](const ScriptArgs &) -> ScriptResults { return {!state.net.listHeld}; });
    host.add("ScriptCB_ResetSkipToPlayerList", [&state](const ScriptArgs &) -> ScriptResults {
        state.net.listOnly = false;
        return {};
    });
    host.add("ScriptCB_GetIPAddr", [&state](const ScriptArgs &) -> ScriptResults {
        return {state.net.network ? state.net.network->address() : "127.0.0.1"};
    });
}

} // namespace

std::u16string textOf(const ShellState &state, SessionProblem problem) {
    const auto text = [&state](const char *key) { return state.localize(std::string("ifs.mp.joinerrors.") + key); };
    switch (problem) {
    case SessionProblem::kNone:
        return {};
    case SessionProblem::kFull:
        return text("full");
    case SessionProblem::kPassword:
        return text("password");
    case SessionProblem::kVersion:
        return text("version");
    case SessionProblem::kBooted:
        return text("booted");
    case SessionProblem::kLost:
        return text("connectlost");
    case SessionProblem::kNotFound:
        return text("cantfind");
    case SessionProblem::kApart:
        return u"The battle here no longer matches the host's.";
    }
    return {};
}

void addNetworkFunctions(ScriptHost &host, ShellState &state) {
    addErrors(host, state);
    addSearching(host, state);
    addJoining(host, state);
    addHosting(host, state);
    addPlayers(host, state);
    // Done, with nothing to show for it.
    for (const char *name : {"BeginJoinSpecial",
                             "BeginMPMetagame",
                             "BeginQuickmatch",
                             "LaunchDSSessionList",
                             "StartLogin",
                             "BeginLeave",
                             "CancelFriends",
                             "CancelLeaderBoardPlayerData",
                             "CancelLogin",
                             "CheckForPatch",
                             "ClearPrevSessionId",
                             "EnableJournal",
                             "BeginFriends",
                             "ResetLeaderBoardPlayerData",
                             "ResetSkipToNTGUI",
                             "SetHostLimit",
                             "SetNetLoginName",
                             "SetNoticeNoCable",
                             "SetVoiceLocalEchoEnable",
                             "SetupAutoNetIsLan",
                             "SetupAutoNetMissions",
                             "UpdateDSSessionList",
                             "UpdateJoin",
                             "UpdateLeave",
                             "UpdateMPMetagame",
                             "UpdateQuickmatch",
                             "VoiceEnable",
                             "AutoNetJoin",
                             "OpenNetShell",
                             "BeginDSSessionList"})
        addAnswer(host, ("ScriptCB_" + std::string(name)).c_str(), {});
    // No.
    for (const char *name :
         {"GetVoiceEnable", "HasServerLaunched", "IsAutoNet", "IsBadNetworkConnection", "IsBootInvitePending",
          "IsCmdlineJoinPending", "IsSpecialJoinPending", "NetWasClient", "NetWasDedicated", "NetWasDedicatedQuit",
          "NetWasHost", "SkipToNTGUI", "GetCmdlineLogin", "GetLeaderBoardPlayerData", "WasSplitscreen", "AllowSkipDNAS",
          "ShouldCheckDNAS", "ShouldCheckPatch"})
        addAnswer(host, ("ScriptCB_" + std::string(name)).c_str(), {});
    for (const char *name :
         {"CanSupportMaxPlayers", "GetAutoNetIsDedicated", "HideDownloadableContent", "IsNetCableIn", "IsNetHWPresent"})
        addAnswer(host, ("ScriptCB_" + std::string(name)).c_str(), 1);
    // How far it is: not begun is 0, failed -1.
    for (const char *name : {"DownloadLeaderBoardData", "IsLoginDone", "LeaderBoardDownloadDone"})
        addAnswer(host, ("ScriptCB_" + std::string(name)).c_str(), -1);
    addAnswer(host, "ScriptCB_IsLeaveDone", 1);
    addAnswer(host, "ScriptCB_GetAutoNetGameName", "");
    addAnswer(host, "ScriptCB_GetAutoNetMode", "");
    addAnswer(host, "ScriptCB_GetAutoNetScript", "");
    addAnswer(host, "ScriptCB_GetFriendListIcon", 0);
    host.add("ScriptCB_IsLegalGamespyString", [](const ScriptArgs &args) -> ScriptResults {
        return {args.kind(0) == ScriptValue::Kind::kText &&
                args.text(0).find_first_not_of(kNameCharacters) == std::string::npos};
    });
    host.add("ScriptCB_GetVKeyboardCharacter", [](const ScriptArgs &args) -> ScriptResults {
        const auto i = size_t(std::max(0.0f, args.number(0)));
        return {std::string(1, kNameCharacters[i < kNameCharacters.size() ? i : 0])};
    });
}

} // namespace reluva::zero::swbf
