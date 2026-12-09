// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sfc/host/mission_spec.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

namespace reluva::sfc {

namespace {

// Enough for a script and its C runtime's heap; the game gives each its own.
constexpr uint32_t kMemoryMb = 64;
// The version the game passes and the spec repeats, 22.0 as a float
// (0x732da8 in 1.0's StarFleet2.exe).
constexpr uint32_t kVersion = 0x41b00000;
// A spec's fields, by the game's copy of it (0x50e27a) and its matcher.
constexpr uint32_t kScript = 0x18;
constexpr uint32_t kSummary = 0x28;
constexpr uint32_t kKind = 0x44;
constexpr uint32_t kLocation = 0x58; // a tMetaLocationSpec's three words, its own at +0x4c
constexpr uint32_t kTeams = 0xd8;    // pointers to tTeamSpecs
constexpr uint32_t kTeamCount = 0x128;
constexpr uint32_t kMaxTeams = 20;
// A tTeamSpec's.
constexpr uint32_t kTeamName = 0x8;
constexpr uint32_t kTeamRaces = 0x50;
constexpr uint32_t kTeamTitle = 0x58;
constexpr uint32_t kTeamBriefings = 0x68; // a string an empire, 16 bytes apart
constexpr uint32_t kTeamSize = 0x10c;
constexpr int kRaces = 8;

// The game's strings: their text's address and length side by side.
std::string readString(const x86::Cpu &cpu, uint32_t at) {
    const uint32_t text = cpu.read32(at);
    const uint32_t length = cpu.read32(at + 4);
    if (text == 0 || length == 0 || length > 0x10000 || !cpu.valid(text, length))
        return {};
    std::string s(length, '\0');
    for (uint32_t i = 0; i < length; ++i)
        s[i] = char(cpu.read8(text + i));
    return s;
}

// The printable runs of 8-bit text in a file.
std::vector<std::string> strings(const std::vector<uint8_t> &data, size_t minimum) {
    std::vector<std::string> all;
    std::string run;
    for (uint8_t c : data) {
        if (c >= 0x20 && c < 0x7f) {
            run.push_back(char(c));
            continue;
        }
        if (run.size() >= minimum)
            all.push_back(run);
        run.clear();
    }
    if (run.size() >= minimum)
        all.push_back(run);
    return all;
}

} // namespace

Error readMissionSpec(const std::string &name, const std::vector<uint8_t> &script, MissionSpec &out) {
    out = MissionSpec();
    x86::Cpu cpu(kMemoryMb << 20);
    x86::Win32Process process(cpu, "StarFleet2.exe");
    const x86::Win32Process::Module *module = nullptr;
    if (Error e = process.load(name, script, module))
        return e;
    if (Error e = process.attach(*module))
        return e;
    const uint32_t entry = module->exportAddress("MissionSpecEntry");
    if (!entry)
        return Error::fail(name + " exports no MissionSpecEntry");
    uint32_t spec = 0;
    if (Error e = cpu.call(entry, {kVersion}, spec))
        return e;
    // The script answers null to a version it wasn't built for.
    if (!spec || !cpu.valid(spec, kTeamCount + 4) || cpu.read32(spec) != kVersion)
        return Error::fail(name + " gave no mission spec");
    out.script = readString(cpu, spec + kScript);
    out.summary = readString(cpu, spec + kSummary);
    out.kind = cpu.read32(spec + kKind);
    out.location = cpu.read32(spec + kLocation);
    out.politics = cpu.read32(spec + kLocation + 4);
    out.hex = cpu.read32(spec + kLocation + 8);
    const uint32_t count = std::min(cpu.read32(spec + kTeamCount), kMaxTeams);
    for (uint32_t t = 0; t < count; ++t) {
        const uint32_t team = cpu.read32(spec + kTeams + 4 * t);
        if (!cpu.valid(team, kTeamSize))
            return Error::fail(name + ": a team's spec isn't in memory");
        MissionTeamSpec side;
        side.name = readString(cpu, team + kTeamName);
        side.races = cpu.read32(team + kTeamRaces);
        side.title = readString(cpu, team + kTeamTitle);
        for (int r = 0; r < kRaces; ++r)
            if (!readString(cpu, team + kTeamBriefings + 16 * uint32_t(r)).empty())
                side.briefings |= 1u << r;
        out.teams.push_back(std::move(side));
    }
    return Error::success();
}

std::string raceNames(uint32_t races) {
    // The game's empires in its order (shiplist.md's races, 0x7afbd8); the
    // bits above the eighth are the Orions, monsters and the rest.
    static const std::array<const char *, kRaces> kNames = {"Federation", "Klingon", "Romulan", "Lyran",
                                                            "Hydran",     "Gorn",    "ISC",     "Mirak"};
    if ((races & 0xff) == 0xff)
        return races == 0xff ? "any empire" : "any empire and others";
    std::string s;
    for (int r = 0; r < kRaces; ++r)
        if (races & (1u << r))
            s += (s.empty() ? "" : ", ") + std::string(kNames[size_t(r)]);
    if (races >> kRaces)
        s += s.empty() ? "others" : ", others";
    return s.empty() ? "none" : s;
}

std::string hexNames(uint32_t hex) {
    // Each bit as the matcher pairs it with a hex's own (0x55b5ef, 0x55b672,
    // 0x55b6db), the hex's planets and bases in the maps' order.
    static const std::array<std::pair<uint32_t, const char *>, 9> kKinds = {{{0x800, "homeworld"},
                                                                             {0x1000, "core world"},
                                                                             {0x4000, "colony"},
                                                                             {0x2000, "asteroid base"},
                                                                             {0x100, "starbase"},
                                                                             {0x80, "battle station"},
                                                                             {0x40, "base station"},
                                                                             {0x200, "weapons platform"},
                                                                             {0x400, "listening post"}}};
    std::string s;
    for (const auto &[bit, name] : kKinds)
        if (hex & bit)
            s += (s.empty() ? "" : ", ") + std::string(name);
    if (s.empty())
        s = "no planet or base asked";
    const uint32_t terrain = hex & 0x3f;
    if (terrain == 0x3f)
        return s + "; any terrain";
    std::string kinds;
    for (int k = 0; k < 6; ++k)
        if (terrain & (1u << k))
            kinds += (kinds.empty() ? "" : " ") + std::to_string(k + 1);
    return s + "; terrain kinds " + (kinds.empty() ? "none" : kinds);
}

std::vector<std::string> scriptLines(const std::vector<uint8_t> &script) {
    // A speaker is a few capitalised words then ": " ("Science Officer: ",
    // "Sevrin: "); a sentence or more follows.
    std::vector<std::string> lines;
    for (const std::string &s : strings(script, 20)) {
        const size_t colon = s.find(": ");
        if (colon == std::string::npos || colon == 0 || colon > 40 || s.size() < colon + 12)
            continue;
        if (!std::isupper(uint8_t(s[0])))
            continue;
        const bool speaker = std::all_of(s.begin(), s.begin() + long(colon), [](char c) {
            return std::isalpha(uint8_t(c)) || c == ' ' || c == '\'' || c == '-' || c == '.';
        });
        if (speaker)
            lines.push_back(s);
    }
    return lines;
}

std::vector<std::string> namedScripts(const std::vector<uint8_t> &script, const std::string &self,
                                      const std::vector<std::string> &known) {
    std::vector<std::string> named;
    for (const std::string &s : strings(script, 4))
        if (s != self && std::find(known.begin(), known.end(), s) != known.end() &&
            std::find(named.begin(), named.end(), s) == named.end())
            named.push_back(s);
    return named;
}

} // namespace reluva::sfc
