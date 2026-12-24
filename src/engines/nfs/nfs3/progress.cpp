// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/nfs3/progress.h"

#include <algorithm>
#include <bit>
#include <iterator>
#include <map>

namespace reluva::nfs::nfs3 {

namespace {

// What each address is: docs/engines/nfs/games/nfs3/systems/achievements.md.
constexpr uint32_t kKindOfPlay = 0x6fd3b0; // 0: one player
constexpr uint32_t kLevel = 0x6fd470;      // the cups': 0 Beginner, 1 Expert
constexpr uint32_t kCodes = 0x6fd4fc;
constexpr uint32_t kTrack = 0x6fd4ac;
constexpr uint32_t kTracksCleared = 0x6fd2b0;
constexpr uint32_t kTracksWon = 0x6fd2b2;

constexpr uint32_t kPlayers = 0x5efa48; // pointers to the cars people drive
constexpr uint32_t kCars = 0x5e1120;
constexpr uint32_t kCarSize = 0x9ac;
constexpr uint32_t kMaxCars = 16;

// Each track's record lap in the release's own records.dat, in steps. The
// player's file isn't asked: any lap run on a new install would beat it.
constexpr uint32_t kRecordLaps[] = {5765, 9579, 9171, 11409, 11009, 11696, 11785, 14576, 8906};

// In a car's record.
constexpr uint32_t kKind = 0x200;
constexpr uint32_t kKindCop = 0x20;
constexpr uint32_t kLapsRun = 0x234;
constexpr uint32_t kLapTimes = 0x240; // 8, in steps
constexpr uint32_t kTopSpeed = 0x2b8; // a float, in m/s
constexpr uint32_t kPlace = 0x2bc;
constexpr uint32_t kState = 0x2c4; // 3: finished
constexpr uint32_t kTickets = 0x2c8;
constexpr uint32_t kArrests = 0x2cc;

// The race's own settings, facts as they are.
const std::map<std::string, uint32_t> &raceSettings() {
    static const std::map<std::string, uint32_t> kSettings = {
        {"race.type", 0x6fd3b8},       {"race.opponents", 0x6fd520}, {"race.laps", 0x6fd4b4},
        {"race.aggressive", 0x6fd4f0}, {"race.backward", 0x6fd4c0},  {"race.mirrored", 0x6fd4c4},
        {"race.night", 0x6fd4c8},      {"race.weather", 0x6fd4cc},
    };
    return kSettings;
}

} // namespace

const std::vector<std::string> &Progress::facts() {
    static const std::vector<std::string> kFacts = [] {
        std::vector<std::string> names = {
            "race.finished",    "race.place",      "race.top-speed",         "race.lap-record",
            "pursuit.cop",      "pursuit.tickets", "pursuit.arrests",        "pursuit.tracks-won",
            "tournament.level", "knockout.level",  "pursuit.tracks-cleared",
        };
        for (const auto &[name, address] : raceSettings())
            names.push_back(name);
        return names;
    }();
    return kFacts;
}

std::optional<int64_t> Progress::fact(const std::string &name) const {
    if (_cpu.read32(kKindOfPlay) != 0)
        return std::nullopt;
    if (name == "tournament.level")
        return _cups[size_t(Cup::kTournament)];
    if (name == "knockout.level")
        return _cups[size_t(Cup::kKnockout)];
    if (name == "pursuit.tracks-won")
        return std::popcount(_cpu.read16(kTracksWon));
    if (name == "pursuit.tracks-cleared")
        return std::popcount(_cpu.read16(kTracksCleared));
    return raceFact(name);
}

std::optional<int64_t> Progress::raceFact(const std::string &name) const {
    const uint32_t at = _racing ? car() : 0;
    if (!at)
        return std::nullopt;
    if (const auto setting = raceSettings().find(name); setting != raceSettings().end())
        return _cpu.read32(setting->second);
    if (name == "race.finished")
        return _cpu.read32(at + kState) == 3;
    if (name == "race.place")
        return _cpu.read32(at + kPlace);
    if (name == "race.top-speed")
        return int64_t(std::bit_cast<float>(_cpu.read32(at + kTopSpeed)) * 3.6f);
    if (name == "race.lap-record") {
        const uint32_t track = _cpu.read32(kTrack);
        if (track >= std::size(kRecordLaps))
            return std::nullopt;
        const uint32_t laps = std::min(_cpu.read32(at + kLapsRun), 8u);
        for (uint32_t lap = 0; lap < laps; ++lap)
            if (_cpu.read32(at + kLapTimes + 4 * lap) < kRecordLaps[track])
                return 1;
        return 0;
    }
    if (name == "pursuit.cop")
        return (_cpu.read32(at + kKind) & kKindCop) != 0;
    if (name == "pursuit.tickets")
        return _cpu.read32(at + kTickets);
    if (name == "pursuit.arrests")
        return _cpu.read32(at + kArrests);
    return std::nullopt;
}

void Progress::stepped() {
    _racing = true;
    _cups[0] = _cups[1] = 0;
}

void Progress::cupWon(Cup cup, int /*cars*/) {
    _cups[size_t(cup)] = _cpu.read32(kLevel) == 0 ? 1 : 2;
}

bool Progress::cheating() const {
    return _cpu.read32(kCodes) != 0;
}

uint32_t Progress::car() const {
    const uint32_t at = _cpu.read32(kPlayers);
    const bool found = at >= kCars && at < kCars + kMaxCars * kCarSize && (at - kCars) % kCarSize == 0;
    return found ? at : 0;
}

} // namespace reluva::nfs::nfs3
