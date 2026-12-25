// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Playing with others can't be done yet: these answer as a computer with no
// one to play with, and what's started fails with an error the menus show.

#include "engines/zero/swbf/shell_state.h"

#include <algorithm>
#include <string_view>

namespace reluva::zero::swbf {

namespace {

// Errors up to here are told and forgotten; from here the menus go back a screen.
constexpr int kLeaveScreen = 6;

// The characters of names on the network, in the on-screen keyboard's order (0x6d4a38).
constexpr std::string_view kNameCharacters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
                                             "[]\\`_^{|}-";

ScriptResults fail(ShellState &state) {
    state.error = kLeaveScreen;
    state.errorText = u"Playing with others isn't in Reluva yet.";
    return {};
}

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

} // namespace

void addNetworkFunctions(ScriptHost &host, ShellState &state) {
    addErrors(host, state);
    for (const char *name :
         {"BeginJoin", "BeginJoinIP", "BeginJoinSpecial", "BeginLobby", "BeginMPMetagame", "BeginQuickmatch",
          "LaunchDSSessionList", "LaunchJoin", "LaunchLobby", "LaunchQuickmatch", "StartLogin"})
        host.add(std::string("ScriptCB_") + name, [&state](const ScriptArgs &) { return fail(state); });
    // Done, with nothing to show for it.
    for (const char *name : {"BeginLeave",
                             "CancelFriends",
                             "CancelJoin",
                             "CancelLeaderBoardPlayerData",
                             "CancelLobby",
                             "CancelLogin",
                             "CancelQuickmatch",
                             "CancelSessionList",
                             "CheckForPatch",
                             "ClearPrevSessionId",
                             "CloseNetShell",
                             "EnableJournal",
                             "BeginFriends",
                             "GetLobbyPlayerFlags",
                             "GetSessionList",
                             "LobbyAction",
                             "ResetLeaderBoardPlayerData",
                             "ResetSkipToNTGUI",
                             "ResetSkipToPlayerList",
                             "SetAmHost",
                             "SetConnectType",
                             "SetDedicated",
                             "SetGameName",
                             "SetHostLimit",
                             "SetInNetGame",
                             "SetNetLoginName",
                             "SetNoticeNoCable",
                             "SetSessionSortMode",
                             "SetSortOrder",
                             "SetVoiceLocalEchoEnable",
                             "SetupAutoNetIsLan",
                             "SetupAutoNetMissions",
                             "UpdateDSSessionList",
                             "UpdateJoin",
                             "UpdateLeave",
                             "UpdateLobby",
                             "UpdateMPMetagame",
                             "UpdateQuickmatch",
                             "UpdateSessionList",
                             "VoiceEnable",
                             "AutoNetJoin",
                             "OpenNetShell",
                             "BeginSessionList",
                             "BeginDSSessionList",
                             "SetNetGameDefaults"})
        addAnswer(host, ("ScriptCB_" + std::string(name)).c_str(), {});
    // No.
    for (const char *name : {"GetAmHost",
                             "GetVoiceEnable",
                             "HasServerLaunched",
                             "InMultiplayer",
                             "InNetGame",
                             "InNetSession",
                             "IsAutoNet",
                             "IsBadNetworkConnection",
                             "IsBootInvitePending",
                             "IsCmdlineJoinPending",
                             "IsDedicated",
                             "IsSessionReady",
                             "IsSpecialJoinPending",
                             "NetWasClient",
                             "NetWasDedicated",
                             "NetWasDedicatedQuit",
                             "NetWasHost",
                             "SkipToNTGUI",
                             "SkipToPlayerList",
                             "GetCmdlineLogin",
                             "GetLeaderBoardPlayerData",
                             "WasSplitscreen",
                             "AllowSkipDNAS",
                             "ShouldCheckDNAS",
                             "ShouldCheckPatch"})
        addAnswer(host, ("ScriptCB_" + std::string(name)).c_str(), {});
    for (const char *name :
         {"CanSupportMaxPlayers", "CheckPlayerListDone", "GetAutoAssignTeams", "GetAutoNetIsDedicated", "GetSortOrder",
          "HideDownloadableContent", "IsNetCableIn", "IsNetHWPresent"})
        addAnswer(host, ("ScriptCB_" + std::string(name)).c_str(), 1);
    // How far it is: not begun is 0, failed -1.
    for (const char *name :
         {"DownloadLeaderBoardData", "IsJoinDone", "IsLoginDone", "IsQuickmatchDone", "LeaderBoardDownloadDone"})
        addAnswer(host, ("ScriptCB_" + std::string(name)).c_str(), -1);
    addAnswer(host, "ScriptCB_IsLeaveDone", 1);
    addAnswer(host, "ScriptCB_GetConnectType", "LAN");
    addAnswer(host, "ScriptCB_GetOnlineService", "GameSpy");
    addAnswer(host, "ScriptCB_GetIPAddr", "127.0.0.1");
    addAnswer(host, "ScriptCB_GetAutoNetGameName", "");
    addAnswer(host, "ScriptCB_GetAutoNetMode", "");
    addAnswer(host, "ScriptCB_GetAutoNetScript", "");
    addAnswer(host, "ScriptCB_GetFriendListIcon", 0);
    addAnswer(host, "ScriptCB_GetLobbyPlayerCount", 0);
    addAnswer(host, "ScriptCB_GetSessionSortMode", 1);
    host.add("ScriptCB_GetNetGameDefaults", [&state](const ScriptArgs &) -> ScriptResults {
        // Players and computers' players now and at most, then the rules.
        return {16, 32, 16, 32, 100, 100, true, true, 0, state.player().heroes, state.player().difficulty, 50, 32};
    });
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
