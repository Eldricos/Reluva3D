// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/text.h"
#include "engines/zero/swbf/shell_state.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <sstream>

namespace reluva::zero::swbf {

namespace {

constexpr int kMostProfiles = 10;
constexpr int kMostConquests = 10;
constexpr int kDeepest = 16;

// The scripts' tables as text: a line for each value, "path kind value", so
// that a save can be read by eye. The path is ".name" and "#number" steps;
// the scripts' names have no spaces.
void writeValue(const std::string &path, const ScriptValue &value, std::string &out) {
    using Kind = ScriptValue::Kind;
    if (value.kind == Kind::kNumber) {
        out += path + "n " + text::format("%.9g", double(value.number)) + "\n";
    } else if (value.kind == Kind::kText) {
        out += path + "t ";
        for (const char c : value.text)
            out += text::format("%02x", unsigned(uint8_t(c)));
        out += "\n";
    } else if (value.kind == Kind::kTable) {
        out += path + "{\n";
        for (size_t i = 0; i < value.items.size(); ++i)
            writeValue(path + "#" + std::to_string(i + 1) + " ", value.items[i], out);
        for (const auto &[name, field] : value.fields)
            writeValue(path + "." + name + " ", field, out);
    }
}

// Where a path leads in a table, making what isn't there.
ScriptValue *follow(ScriptValue &root, std::istringstream &path, std::string &last) {
    ScriptValue *at = &root;
    for (int depth = 0; depth < kDeepest && path >> last; ++depth) {
        if (last[0] == '#') {
            const size_t i = std::strtoul(last.c_str() + 1, nullptr, 10);
            if (i == 0 || i > at->items.size() + 1)
                return nullptr;
            if (i > at->items.size())
                at->items.emplace_back();
            at = &at->items[i - 1];
        } else if (last[0] == '.') {
            at = &at->fields[last.substr(1)];
        } else {
            return at;
        }
    }
    return nullptr;
}

std::string writeTable(const ScriptValue &table) {
    std::string out;
    writeValue({}, table, out);
    return out;
}

ScriptValue readTable(const std::string &text) {
    ScriptValue root;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        std::istringstream path(line);
        std::string kind;
        ScriptValue *value = follow(root, path, kind);
        std::string rest;
        path >> rest;
        if (!value)
            continue;
        if (kind == "{") {
            *value = ScriptValue::table();
        } else if (kind == "n") {
            *value = ScriptValue(float(std::atof(rest.c_str())));
        } else if (kind == "t") {
            std::string bytes;
            for (size_t i = 0; i + 1 < rest.size(); i += 2)
                bytes += char(std::strtoul(rest.substr(i, 2).c_str(), nullptr, 16));
            *value = ScriptValue(bytes);
        }
    }
    return root;
}

std::string dateText(int64_t seconds) {
    const auto when = std::time_t(seconds);
    const std::tm *local = std::localtime(&when);
    char text[32] = "";
    if (local)
        std::strftime(text, sizeof text, "%Y-%m-%d %H:%M", local);
    return text;
}

// The scripts are told how something went once they're done asking for it.
void tellSoon(ScriptHost &host, ShellState &state, const char *function, bool ok) {
    state.soon.push_back([&host, function, ok] { host.call(function, {ok}); });
}

bool saveProfile(ShellState &state, Profile &profile) {
    if (profile.name.empty() || !state.profiles.save(profile.name, profile.write()))
        return false;
    profile.changed = false;
    return true;
}

bool loadProfile(ShellState &state, const std::u16string &name, Profile &profile) {
    const auto text = state.profiles.load(name);
    if (!text || profile.read(*text))
        return false;
    profile.name = name;
    return true;
}

// Which player a script means: from 1.
Profile *playerOf(ShellState &state, const ScriptArgs &args, int i) {
    const int number = int(args.number(i, 1));
    return number >= 1 && size_t(number) <= state.players.size() ? &state.players[size_t(number) - 1] : nullptr;
}

void addProfileFunctions(ScriptHost &host, ShellState &state) {
    host.add("ScriptCB_GetLoginList", [&host, &state](const ScriptArgs &args) -> ScriptResults {
        ScriptValue list = ScriptValue::table();
        const auto saved = state.profiles.list();
        const auto isLoaded = [&saved](const std::u16string &name) {
            return std::any_of(saved.begin(), saved.end(), [&name](const auto &e) { return e.name == name; });
        };
        for (const Profile &player : state.players) {
            if (player.name.empty() || isLoaded(player.name))
                continue;
            ScriptValue row = ScriptValue::table();
            row.fields["showstr"] = player.name;
            list.items.push_back(row);
        }
        for (const SavedFiles::Entry &entry : saved) {
            ScriptValue row = ScriptValue::table();
            row.fields["showstr"] = entry.name;
            row.fields["memslot"] = 1;
            list.items.push_back(row);
        }
        // How many there may be: always a few more than there are.
        const int most = std::min(int(list.items.size()) + 5, kMostProfiles);
        host.setGlobal(args.text(0), list);
        return {most};
    });
    host.add("ScriptCB_AddProfile", [&state](const ScriptArgs &args) -> ScriptResults {
        const std::u16string name = args.wideText(0);
        if (name.empty())
            return {ScriptValue()};
        state.players[0] = Profile();
        state.players[0].name = name;
        state.profile = 0;
        return {1};
    });
    host.add("ScriptCB_IsPlayerLoggedIn", [&state](const ScriptArgs &) -> ScriptResults {
        return {state.player().name.empty() ? ScriptValue() : ScriptValue(state.profile + 1)};
    });
    const auto name = [&state](const ScriptArgs &) -> ScriptResults {
        return {state.player().name.empty() ? ScriptValue() : ScriptValue(state.player().name)};
    };
    host.add("ScriptCB_GetCurrentProfileName", name);
    host.add("ScriptCB_GetCurrentProfileNetName", name);
    host.add("ScriptCB_GetProfileName", [&state](const ScriptArgs &args) -> ScriptResults {
        const Profile *player = playerOf(state, args, 0);
        return {player && !player->name.empty() ? ScriptValue(player->name) : ScriptValue()};
    });
    host.add("ScriptCB_SwapActiveProfileSlots", [&state](const ScriptArgs &) -> ScriptResults {
        std::swap(state.players[0], state.players[1]);
        return {};
    });
    host.add("ScriptCB_Logout", [&state](const ScriptArgs &) -> ScriptResults {
        state.players.fill({});
        state.profile = 0;
        return {};
    });
    host.add("ScriptCB_TrimLoginName",
             [](const ScriptArgs &args) -> ScriptResults { return {text::trim(args.text(0))}; });
    const auto isFree = [&state](const std::u16string &wanted) {
        return !state.profiles.has(wanted) && std::none_of(state.players.begin(), state.players.end(),
                                                           [&wanted](const Profile &p) { return p.name == wanted; });
    };
    host.add("ScriptCB_IsUniqueLoginName",
             [isFree](const ScriptArgs &args) -> ScriptResults { return {isFree(args.wideText(0))}; });
    host.add("ScriptCB_GetUniqueLoginName", [&state, isFree](const ScriptArgs &) -> ScriptResults {
        // "Player %d", with the first number that's free.
        constexpr uint32_t kNameText = 0x3802f15b;
        constexpr std::u16string_view kNumber = u"%d";
        const auto text = state.texts.find(kNameText);
        const std::u16string base = text == state.texts.end() ? u"Player %d" : toUtf16(text->second);
        const size_t at = base.find(kNumber);
        std::u16string wanted = base;
        for (int i = 1; at != std::u16string::npos && (i == 1 || !isFree(wanted)); ++i)
            wanted = std::u16string(base).replace(at, kNumber.size(), toUtf16(std::to_string(i)));
        return {wanted};
    });
    host.add("ScriptCB_IsCurProfileDirty",
             [&state](const ScriptArgs &) -> ScriptResults { return {state.player().changed}; });
    host.add("ScriptCB_IsProfileDirty", [&state](const ScriptArgs &args) -> ScriptResults {
        const Profile *player = playerOf(state, args, 0);
        return {player && !player->name.empty() && player->changed};
    });
    host.add("ScriptCB_SetProfileNotDirty", [&state](const ScriptArgs &args) -> ScriptResults {
        if (Profile *player = playerOf(state, args, 0))
            player->changed = false;
        return {};
    });
    host.add("ScriptCB_MarkCurrentProfile", [&state](const ScriptArgs &) -> ScriptResults {
        state.marked = state.players[0];
        return {};
    });
    host.add("ScriptCB_ReloadMarkedProfile", [&state](const ScriptArgs &) -> ScriptResults {
        state.players[0] = state.marked;
        return {};
    });
    host.add("ScriptCB_StartLoadProfile", [&host, &state](const ScriptArgs &args) -> ScriptResults {
        bool ok = true;
        for (int i = 0; i < 2; ++i)
            if (args.kind(i) == ScriptValue::Kind::kText)
                ok = loadProfile(state, args.wideText(i), state.players[size_t(i)]) && ok;
        tellSoon(host, state, "ifs_saveop_LoadProfileDone", ok);
        return {};
    });
    host.add("ScriptCB_StartSaveProfile", [&host, &state](const ScriptArgs &args) -> ScriptResults {
        Profile *player = playerOf(state, args, 0);
        tellSoon(host, state, "ifs_saveop_SaveProfileDone", player && saveProfile(state, *player));
        return {};
    });
    host.add("ScriptCB_StartDeleteProfile", [&host, &state](const ScriptArgs &args) -> ScriptResults {
        const std::u16string wanted = args.wideText(0);
        const bool ok = state.profiles.remove(wanted);
        for (Profile &player : state.players)
            if (player.name == wanted)
                player = Profile();
        tellSoon(host, state, "ifs_saveop_DeleteProfileDone", ok);
        return {};
    });
    host.add("ScriptCB_DoesProfileExistOnCard", [&state](const ScriptArgs &args) -> ScriptResults {
        const Profile *player = playerOf(state, args, 0);
        return {player && state.profiles.has(player->name)};
    });
}

void addConquestFunctions(ScriptHost &host, ShellState &state) {
    // The splitscreen's are the same here: each has the same folder.
    for (const char *name : {"ScriptCB_GetSavedMetagameList", "ScriptCB_GetSavedMetagameListSplitScreen"})
        host.add(name, [&host, &state](const ScriptArgs &args) -> ScriptResults {
            ScriptValue list = ScriptValue::table();
            const auto saved = state.conquests.list();
            if (args.isTrue(1) && saved.size() < size_t(kMostConquests)) {
                ScriptValue row = ScriptValue::table();
                row.fields["namestr"] = state.localize("ifs.meta.load.saveasnew");
                list.items.push_back(row);
            }
            for (const SavedFiles::Entry &entry : saved) {
                ScriptValue row = ScriptValue::table();
                row.fields["filename"] = entry.name;
                row.fields["namestr"] = entry.name;
                row.fields["datestr"] = toUtf16(dateText(entry.modified));
                if (toUtf8(entry.name) == state.conquestName)
                    row.fields["isCurrent"] = 1;
                list.items.push_back(row);
            }
            host.setGlobal(args.text(0), list);
            return {};
        });
    const auto load = [&host, &state](const ScriptArgs &args) -> ScriptResults {
        const auto text = state.conquests.load(args.wideText(0));
        if (text) {
            ScriptValue saved = readTable(*text);
            state.conquest = std::move(saved.fields["galaxy"]);
            state.conquestPlayers = std::move(saved.fields["players"]);
            state.conquestName = toUtf8(args.wideText(0));
        }
        tellSoon(host, state, "ifs_saveop_LoadMetagameDone", text.has_value());
        return {};
    };
    const auto save = [&host, &state](const ScriptArgs &args) -> ScriptResults {
        std::u16string name = args.wideText(0);
        // Without a name it's a new one: the player's, and a number.
        for (int i = 1; name.empty(); ++i) {
            const std::u16string wanted = state.player().name + toUtf16(" " + std::to_string(i));
            if (!state.conquests.has(wanted))
                name = wanted;
        }
        ScriptValue saved = ScriptValue::table();
        saved.fields = {{"galaxy", state.conquest}, {"players", state.conquestPlayers}};
        const bool ok = state.conquests.save(name, writeTable(saved));
        if (ok)
            state.conquestName = toUtf8(name);
        tellSoon(host, state, "ifs_saveop_SaveMetagameDone", ok);
        return {};
    };
    const auto remove = [&host, &state](const ScriptArgs &args) -> ScriptResults {
        const bool ok = state.conquests.remove(args.wideText(0));
        tellSoon(host, state, "ifs_saveop_DeleteMetagameDone", ok);
        return {};
    };
    const auto exists = [&state](const ScriptArgs &args) -> ScriptResults {
        return {state.conquests.has(args.wideText(0))};
    };
    for (const std::string end : {"", "SplitScreen"}) {
        host.add("ScriptCB_StartLoadMetagame" + end, load);
        host.add("ScriptCB_StartSaveMetagame" + end, save);
        host.add("ScriptCB_StartDeleteMetagame" + end, remove);
        host.add("ScriptCB_DoesMetagameExistOnCard" + end, exists);
    }
    host.add("ScriptCB_StartNewMetagame", [&state](const ScriptArgs &) -> ScriptResults {
        state.conquestName.clear();
        return {1};
    });
    host.add("ScriptCB_SaveMetagameState", [&host, &state](const ScriptArgs &) -> ScriptResults {
        state.conquest = host.global("metagame_state");
        state.conquestPlayers = host.global("metagame_state_local");
        return {};
    });
    host.add("ScriptCB_LoadMetagameState", [&host, &state](const ScriptArgs &) -> ScriptResults {
        if (state.conquest.kind == ScriptValue::Kind::kTable)
            host.mergeGlobal("metagame_state", state.conquest);
        if (state.conquestPlayers.kind == ScriptValue::Kind::kTable)
            host.mergeGlobal("metagame_state_local", state.conquestPlayers);
        return {};
    });
    host.add("ScriptCB_IsMetagameStateSaved", [&state](const ScriptArgs &) -> ScriptResults {
        return {state.conquest.kind == ScriptValue::Kind::kTable};
    });
    host.add("ScriptCB_DeleteSavedMetagameState", [&state](const ScriptArgs &) -> ScriptResults {
        state.conquest = {};
        state.conquestPlayers = {};
        return {};
    });
}

} // namespace

void addSaveFunctions(ScriptHost &host, ShellState &state) {
    // The answer to a question about a save, of which these have none.
    addAnswer(host, "ScriptCB_LoadSavePopupResult", {});
    addProfileFunctions(host, state);
    addConquestFunctions(host, state);
    host.add("ScriptCB_StartPreOp", [&host, &state](const ScriptArgs &) -> ScriptResults {
        tellSoon(host, state, "ifs_saveop_PreOpDone", true);
        return {};
    });
    host.add("ScriptCB_StartInitialMemcardCheck", [&host, &state](const ScriptArgs &) -> ScriptResults {
        tellSoon(host, state, "ifs_saveop_InitialMemcardCheckDone", true);
        return {};
    });
    // There's no memory card to change on the way.
    addAnswer(host, "ScriptCB_MarkMemoryCard", {});
    addAnswer(host, "ScriptCB_CheckMemoryCardMark", 1);
    addAnswer(host, "ScriptCB_DoInitialMemcardCheck", {});
}

} // namespace reluva::zero::swbf
