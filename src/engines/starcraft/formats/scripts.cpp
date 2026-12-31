// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/scripts.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/mpq.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace reluva::starcraft {

namespace {

/**
 * A command. Its operands, a letter each: b a byte; w two bytes; d four;
 * g two, a place in the script to go to; s two, a place where another
 * script starts; n a byte that counts the two-byte numbers after it.
 */
struct CommandInfo {
    const char *name;
    const char *operands;
    bool last = false; ///< Nothing follows it.
};

// By the lengths the game's own readers take (0x40a3a5).
constexpr CommandInfo kAnimationCommands[] = {
    {"frame", "w"},
    {"frame of terrain", "w"},
    {"move x", "b"},
    {"move y", "b"},
    {"move", "bb"},
    {"wait", "b"},
    {"wait between", "bb"},
    {"go to", "g", true},
    {"picture over", "wbb"},
    {"picture under", "wbb"},
    {"picture over at special place", "w"},
    {"picture under at special place", "w"},
    {"nothing", ""},
    {"picture over at place", "wbb"},
    {"picture under at place", "wbb"},
    {"sprite above", "wbb"},
    {"sprite below", "wbb"},
    {"sprite on ground", "wbb"},
    {"moving sprite", "w"},
    {"sprite facing same", "wbb"},
    {"sprite below facing same", "wbb"},
    {"sprite above at place", "wb"},
    {"end", "", true},
    {"mirror", "b"},
    {"sound", "w"},
    {"sound of", "n"},
    {"sound between", "ww"},
    {"hit", ""},
    {"hit with sound of", "n"},
    {"same frame as main picture", ""},
    {"maybe go to", "bg"},
    {"turn left", "b"},
    {"turn right", "b"},
    {"turn right without target", ""},
    {"turn either way", "b"},
    {"step ahead", "b"},
    {"set sprite flags", "b"},
    {"attack with", "b"},
    {"attack", ""},
    {"cast", ""},
    {"use weapon", "b"},
    {"move ahead", "b"},
    {"can attack again", ""},
    {"frame facing as main picture", "b"},
    {"frame set as main picture", "b"},
    {"clear a flag", ""},
    {"start uninterrupted", ""},
    {"end uninterrupted", ""},
    {"wait while attacking", ""},
    {"attack from distance", "b"},
    {"hide", ""},
    {"show", ""},
    {"face", "b"},
    {"call", "g"},
    {"return", "", true},
    {"set speed", "w"},
    {"flame at place", "b"},
    {"go to unless main picture", "g"},
    {"go to if target within", "wg"},
    {"go to if target towards", "wwg"},
    {"go to if facing", "wwg"},
    {"shadow", "bb"},
    {"nothing", ""},
    {"go to if in the air", "g"},
    {"set picture's number", "w"},
    {"clear sprite flags", "b"},
    {"sprite above if it fits", "wbb"},
    {"nothing", ""},
    {"hit", ""},
};

// By running each in the game's code (0x49311c) and seeing what it reads.
constexpr CommandInfo kComputerCommands[] = {
    {"go to", "g", true},
    {"go to if it has no", "wg"},
    {"wait", "w"},
    {"start town", ""},
    {"start town in area", ""},
    {"expand", "bs"},
    {"build", "bwb"},
    {"upgrade", "bwb"},
    {"research", "wb"},
    {"wait until built", "bw"},
    {"wait until begun", "bw"},
    {"clear attack", ""},
    {"add to attack", "bw"},
    {"prepare attack", ""},
    {"attack", ""},
    {"wait for flag 1", ""},
    {"reset regions", ""},
    {"build bunkers", ""},
    {"wait for bunkers", ""},
    {"defence 1: build", "bw"},
    {"defence 2: build", "bw"},
    {"defence 3: build", "bw"},
    {"defence 4: build", "bw"},
    {"defence 1: use", "bw"},
    {"defence 2: use", "bw"},
    {"defence 3: use", "bw"},
    {"defence 4: use", "bw"},
    {"clear defence 1", ""},
    {"clear defence 2", ""},
    {"clear defence 3", ""},
    {"clear defence 4", ""},
    {"attack with every unit", "b"},
    {"make enemies of players here", ""},
    {"make allies of players here", ""},
    {"set least guard", "b"},
    {"set flag 4", ""},
    {"stop", "", true},
    {"give units to rescuers", ""},
    {"send dark templars here", ""},
    {"debug message", "g", true},
    {"fail", "", true},
    {"enter bunkers here", ""},
    {"value this area more", ""},
    {"set flag 8", ""},
    {"clear flag 8", ""},
    {"set minutes between nukes", "b"},
    {"set largest attack", "w"},
    {"clear combat data", ""},
    {"maybe go to", "bg"},
    {"go to after minutes", "bg"},
    {"set flag 16", ""},
    {"clear flag 16", ""},
    {"build turrets", ""},
    {"wait for turrets", ""},
    {"clear flag 4", ""},
    {"weigh attack", "w"},
    {"set flag 32", ""},
    {"go to by enemy's race", "ggg"},
    {"go to if area smaller than", "bg"},
    {"move workers here", "b"},
    {"go to if enemy is near", "g"},
    {"guard here", "wb"},
    {"train and wait until built", "bw"},
    {"guard resources", "w"},
    {"call", "g"},
    {"return", "", true},
    {"go to if attack is weaker", "g"},
    {"set gas workers", "b"},
    {"set default script", "s"},
    {"build now", "bw"},
    {"train", "bw"},
    {"wait for flag 1024", ""},
    {"start beside", "s"},
    {"go to unless enemy suits", "bg"},
    {"nothing", "w"},
    {"set most", "bw"},
    {"train and wait until begun", "bw"},
    {"set flag 2048", ""},
    {"wait until it has", "bw"},
    {"set number 79", "b"},
    {"set target area", ""},
    {"patrol to target area", ""},
    {"give resources if poor", ""},
    {"add spare to attack", "bbw"},
    {"go to if it has resources", "wwg"},
    {"enter transports here", ""},
    {"leave transports here", ""},
    {"share sight with", "b"},
    {"stop sharing sight with", "b"},
    {"nuke here", ""},
    {"nothing", ""},
    {"clear lone regions", ""},
    {"guard where units are", ""},
    {"go to if enemy has", "wg"},
    {"go to if enemy exists and it has resources", "wwg"},
    {"go to by start's number", "bbg"},
    {"add to attack at first start", "bw"},
    {"stop the scripts that may be stopped", ""},
    {"may be stopped", ""},
    {"wait for regions", ""},
    {"prepare attack at once", ""},
    {"guard dogs here", ""},
    {"start time between nukes", ""},
    {"web here", ""},
    {"recall here", ""},
    {"set random seed", "d"},
    {"go to if it has", "wg"},
    {"fill nuclear silo", ""},
    {"make unit at", "www"},
    {"nuke at", "ww"},
    {"help allies", ""},
    {"expand to", "bs"},
    {"go to if towns are", "bg"},
};

constexpr const char *kAnimationNames[] = {
    "start",
    "die",
    "attack ground",
    "attack air",
    "?",
    "attack ground again",
    "attack air again",
    "cast",
    "stop attacking ground",
    "stop attacking air",
    "?",
    "move",
    "stop moving",
    "special 1",
    "special 2",
    "nearly built",
    "built",
    "land",
    "lift off",
    "work",
    "stop working",
    "warp in",
    "?",
    "start in the editor",
    "disable",
    "burrow",
    "unburrow",
    "enable",
};

std::span<const CommandInfo> commandsOf(ScriptFile::Kind kind) {
    if (kind == ScriptFile::Kind::kAnimations)
        return kAnimationCommands;
    return kComputerCommands;
}

/** Reads the command at `at` and moves past it; false if it doesn't fit before `end`. */
bool readCommand(std::span<const uint8_t> data, size_t end, const char *operands, size_t &at,
                 std::vector<uint32_t> &out) {
    ++at;
    const auto take = [&](size_t bytes) {
        if (at + bytes > end)
            return false;
        uint32_t value = 0;
        for (size_t i = 0; i < bytes; ++i)
            value |= uint32_t(data[at + i]) << (8 * i);
        out.push_back(value);
        at += bytes;
        return true;
    };
    for (const char *o = operands; *o != 0; ++o) {
        if (*o == 'n') {
            if (!take(1))
                return false;
            for (uint32_t left = out.back(); left > 0; --left)
                if (!take(2))
                    return false;
        } else if (!take(*o == 'b' ? 1 : *o == 'd' ? 4 : 2)) {
            return false;
        }
    }
    return true;
}

} // namespace

Error ScriptFile::open(std::span<const uint8_t> data, Kind as) {
    kind = as;
    scripts.clear();
    commands.clear();
    const bool pictures = kind == Kind::kAnimations;
    const size_t row = kind == Kind::kAnimations ? 4 : kind == Kind::kComputer ? 16 : 8;
    if (data.size() < 4)
        return Error::fail("it's empty");
    // Older files start with the list itself, whose first row is no offset.
    const uint32_t first = readLE32(data.data());
    const bool older = first > 0xffff;
    const size_t list = older ? 0 : first;
    const size_t end = older ? data.size() : list;

    std::vector<size_t> todo;
    size_t at = list;
    while (true) {
        if (at + 4 > data.size())
            return Error::fail("its list of scripts is cut short");
        if (pictures ? readLE16(&data[at]) == 0xffff : readLE32(&data[at]) == 0)
            break;
        if (at + row > data.size())
            return Error::fail("its list of scripts is cut short");
        Script script;
        if (pictures) {
            script.name = std::to_string(readLE16(&data[at]));
            const size_t header = readLE16(&data[at + 2]);
            if (header + 8 > end || !std::ranges::equal(data.subspan(header, 4), std::string("SCPE")))
                return Error::fail("animation " + script.name + " has no header");
            const size_t count = size_t(data[header + 4]) + 1;
            if (header + 8 + count * 2 > end)
                return Error::fail("animation " + script.name + " is cut short");
            for (size_t i = 0; i < count; ++i)
                script.starts.push_back(readLE16(&data[header + 8 + i * 2]));
        } else {
            script.name.assign(data.begin() + long(at), data.begin() + long(at) + 4);
            const uint32_t start = readLE32(&data[at + 4]);
            if (start >= end)
                return Error::fail("the script " + script.name + " starts outside the file");
            script.starts.push_back(uint16_t(start));
            if (kind == Kind::kComputer) {
                script.title = readLE32(&data[at + 8]);
                script.flags = readLE32(&data[at + 12]);
            }
        }
        for (const uint16_t start : script.starts)
            if (start != 0)
                todo.push_back(start);
        scripts.push_back(std::move(script));
        at += row;
    }

    const std::span<const CommandInfo> known = commandsOf(kind);
    std::vector<bool> taken(end, false);
    while (!todo.empty()) {
        at = todo.back();
        todo.pop_back();
        while (at >= end || !commands.contains(uint16_t(at))) {
            if (at >= end || taken[at])
                return Error::fail("a script goes where there's no command");
            const size_t start = at;
            Command command;
            command.code = data[at];
            if (command.code >= known.size())
                return Error::fail("a script has an unknown command, " + std::to_string(command.code));
            const CommandInfo &info = known[command.code];
            if (!readCommand(data, end, info.operands, at, command.operands))
                return Error::fail("a script is cut short");
            for (size_t i = start; i < at; ++i) {
                if (taken[i])
                    return Error::fail("two commands share their bytes");
                taken[i] = true;
            }
            const std::string letters = info.operands;
            for (size_t i = 0; i < letters.size(); ++i)
                if (letters[i] == 'g' || letters[i] == 's')
                    todo.push_back(command.operands[i]);
            commands.emplace(uint16_t(start), std::move(command));
            if (info.last)
                break;
        }
    }
    return Error::success();
}

std::string ScriptFile::describe(const Command &command) const {
    const std::span<const CommandInfo> known = commandsOf(kind);
    std::string out = command.code < known.size() ? known[command.code].name : "?";
    for (const uint32_t operand : command.operands)
        out += " " + std::to_string(operand);
    return out;
}

std::optional<ScriptFile::Kind> scriptKind(const std::string &name) {
    const std::string plain = fs::toLower(normalizeArchiveName(name));
    for (const auto &[file, kind] : {std::pair{"iscript.bin", ScriptFile::Kind::kAnimations},
                                     std::pair{"aiscript.bin", ScriptFile::Kind::kComputer},
                                     std::pair{"bwscript.bin", ScriptFile::Kind::kBroodWar}})
        if (plain == std::string("scripts/") + file)
            return kind;
    return {};
}

std::string animationName(size_t animation) {
    return animation < std::size(kAnimationNames) ? kAnimationNames[animation] : "?";
}

} // namespace reluva::starcraft
