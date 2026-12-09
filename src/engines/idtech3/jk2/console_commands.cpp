// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/jk2/console_commands.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

namespace reluva::idtech3::jk2 {

namespace {

bool startsWithIgnoringCase(std::string_view name, std::string_view start) {
    if (name.size() < start.size())
        return false;
    for (size_t i = 0; i < start.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(name[i])) != std::tolower(static_cast<unsigned char>(start[i])))
            return false;
    return true;
}

bool isSpace(char c) {
    return static_cast<unsigned char>(c) <= ' ';
}

} // namespace

uint8_t genericCommand(std::string_view name) {
    // Each one's handler sets the number for the next command (jk2mp.exe
    // 0x406b10 for use_sentry; added 0x408343 on), which takes it once
    // (0x4076de). 1.04's are the same.
    static constexpr std::array<std::string_view, 20> kNames = {
        "sv_saberswitch",  "engage_duel",           "force_heal",   "force_speed",   "force_throw",
        "force_pull",      "force_distract",        "force_rage",   "force_protect", "force_absorb",
        "force_healother", "force_forcepowerother", "force_seeing", "use_seeker",    "use_field",
        "use_bacta",       "use_electrobinoculars", "zoom",         "use_sentry",    "saberAttackCycle"};
    for (size_t i = 0; i < kNames.size(); ++i)
        if (name.size() == kNames[i].size() && startsWithIgnoringCase(name, kNames[i]))
            return uint8_t(i + 1);
    return 0;
}

const std::vector<std::string_view> &engineCommands() {
    // jk2mp.exe 1.02a's, as its cmdlist gives them, and its renderer's
    // (added 0x47f77c on).
    static const std::vector<std::string_view> kNames = {"+altattack",
                                                         "+attack",
                                                         "+back",
                                                         "+button0",
                                                         "+button1",
                                                         "+button2",
                                                         "+button3",
                                                         "+button4",
                                                         "+button5",
                                                         "+button6",
                                                         "+button7",
                                                         "+button8",
                                                         "+button9",
                                                         "+button10",
                                                         "+button11",
                                                         "+button12",
                                                         "+button13",
                                                         "+button14",
                                                         "+force_drain",
                                                         "+force_grip",
                                                         "+force_lightning",
                                                         "+forward",
                                                         "+left",
                                                         "+lookdown",
                                                         "+lookup",
                                                         "+mlook",
                                                         "+movedown",
                                                         "+moveleft",
                                                         "+moveright",
                                                         "+moveup",
                                                         "+right",
                                                         "+speed",
                                                         "+strafe",
                                                         "+taunt",
                                                         "+use",
                                                         "+useforce",
                                                         "-altattack",
                                                         "-attack",
                                                         "-back",
                                                         "-button0",
                                                         "-button1",
                                                         "-button2",
                                                         "-button3",
                                                         "-button4",
                                                         "-button5",
                                                         "-button6",
                                                         "-button7",
                                                         "-button8",
                                                         "-button9",
                                                         "-button10",
                                                         "-button11",
                                                         "-button12",
                                                         "-button13",
                                                         "-button14",
                                                         "-force_drain",
                                                         "-force_grip",
                                                         "-force_lightning",
                                                         "-forward",
                                                         "-left",
                                                         "-lookdown",
                                                         "-lookup",
                                                         "-mlook",
                                                         "-movedown",
                                                         "-moveleft",
                                                         "-moveright",
                                                         "-moveup",
                                                         "-right",
                                                         "-speed",
                                                         "-strafe",
                                                         "-taunt",
                                                         "-use",
                                                         "-useforce",
                                                         "bind",
                                                         "bindlist",
                                                         "centerview",
                                                         "changeVectors",
                                                         "cinematic",
                                                         "clear",
                                                         "clientinfo",
                                                         "clientkick",
                                                         "cmd",
                                                         "cmdlist",
                                                         "condump",
                                                         "configstrings",
                                                         "connect",
                                                         "crash",
                                                         "cvar_restart",
                                                         "cvarlist",
                                                         "demo",
                                                         "devmap",
                                                         "devmapall",
                                                         "devmapmdl",
                                                         "dir",
                                                         "disconnect",
                                                         "dumpuser",
                                                         "echo",
                                                         "engage_duel",
                                                         "error",
                                                         "exec",
                                                         "fdir",
                                                         "force_absorb",
                                                         "force_distract",
                                                         "force_forcepowerother",
                                                         "force_heal",
                                                         "force_healother",
                                                         "force_protect",
                                                         "force_pull",
                                                         "force_rage",
                                                         "force_seeing",
                                                         "force_speed",
                                                         "force_throw",
                                                         "forcepowers",
                                                         "freeze",
                                                         "fs_openedList",
                                                         "fs_referencedList",
                                                         "globalservers",
                                                         "heartbeat",
                                                         "in_restart",
                                                         "kick",
                                                         "killserver",
                                                         "localservers",
                                                         "map",
                                                         "map_restart",
                                                         "meminfo",
                                                         "messagemode",
                                                         "messagemode2",
                                                         "messagemode3",
                                                         "messagemode4",
                                                         "midiinfo",
                                                         "model",
                                                         "music",
                                                         "net_restart",
                                                         "path",
                                                         "ping",
                                                         "play",
                                                         "quit",
                                                         "rcon",
                                                         "reconnect",
                                                         "record",
                                                         "reset",
                                                         "saberAttackCycle",
                                                         "sectorlist",
                                                         "serverinfo",
                                                         "serverstatus",
                                                         "set",
                                                         "seta",
                                                         "setenv",
                                                         "sets",
                                                         "setu",
                                                         "showip",
                                                         "snd_restart",
                                                         "soundinfo",
                                                         "soundlist",
                                                         "soundstop",
                                                         "spdevmap",
                                                         "spmap",
                                                         "status",
                                                         "stoprecord",
                                                         "sv_saberswitch",
                                                         "svsay",
                                                         "systeminfo",
                                                         "toggle",
                                                         "toggleconsole",
                                                         "touchFile",
                                                         "unbind",
                                                         "unbindall",
                                                         "use_bacta",
                                                         "use_electrobinoculars",
                                                         "use_field",
                                                         "use_seeker",
                                                         "use_sentry",
                                                         "vid_restart",
                                                         "vminfo",
                                                         "vmprofile",
                                                         "vstr",
                                                         "wait",
                                                         "writeconfig",
                                                         "zone_details",
                                                         "zone_stats",
                                                         "zoom",
                                                         "gfxinfo",
                                                         "imagecacheinfo",
                                                         "imagelist",
                                                         "modelcacheinfo",
                                                         "modelist",
                                                         "modellist",
                                                         "r_we",
                                                         "screenshot",
                                                         "screenshot_tga",
                                                         "shaderlist",
                                                         "skinlist"};
    return kNames;
}

Completion completeCommand(const std::string &line, const std::vector<std::string> &names) {
    // jk2mp.exe 0x408960: the first word, less a \ or / before it.
    Completion out{line, {}};
    size_t at = 0;
    while (at < line.size() && isSpace(line[at]))
        ++at;
    const bool quoted = at < line.size() && line[at] == '"';
    const size_t begin = at + (quoted ? 1 : 0);
    size_t end = begin;
    while (end < line.size() && (quoted ? line[end] != '"' : !isSpace(line[end])))
        ++end;
    std::string word = line.substr(begin, end - begin);
    if (!word.empty() && (word[0] == '\\' || word[0] == '/'))
        word.erase(0, 1);
    if (word.empty())
        return out;
    // The first name that matches, cut back to what each later one
    // shares with it (0x408ad0).
    std::string shared;
    for (const std::string &name : names) {
        if (!startsWithIgnoringCase(name, word))
            continue;
        // A name added twice is the first's (Cmd_AddCommand refuses the
        // second): the client game adds some the engine has.
        const bool again = std::any_of(out.matches.begin(), out.matches.end(), [&](const std::string &m) {
            return m.size() == name.size() && startsWithIgnoringCase(m, name);
        });
        if (again)
            continue;
        if (out.matches.empty()) {
            shared = name;
        } else {
            size_t n = 0;
            while (n < shared.size() && n < name.size() &&
                   std::tolower(static_cast<unsigned char>(shared[n])) ==
                       std::tolower(static_cast<unsigned char>(name[n])))
                ++n;
            shared.resize(n);
        }
        out.matches.push_back(name);
    }
    if (out.matches.empty())
        return out;
    // The rest of the line as typed, from after the word (0x408bc0).
    const size_t found = line.find(word);
    const std::string rest = line.substr(found == std::string::npos ? end : found + word.size());
    const bool alone = rest.find_first_not_of(" \t\r\n\"") == std::string::npos;
    if (out.matches.size() == 1) {
        out.line = "\\" + shared + (alone ? std::string(" ") : rest);
        out.matches.clear();
    } else {
        out.line = "\\" + shared + rest;
    }
    return out;
}

} // namespace reluva::idtech3::jk2
