// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nfs/nfs2se/progress.h"

#include "common/fs.h"

#include <algorithm>
#include <iterator>
#include <map>

namespace reluva::nfs::nfs2se {

namespace {

// What each address is: docs/engines/nfs/games/nfs2se/systems/achievements.md.
// They're nfs2sen.exe's; nfs2sea.exe has all of them this much later.
constexpr uint32_t kGlideShift = 0x32cf0;

constexpr uint32_t kKindOfPlay = 0x4dd2e8; // 0: one player
constexpr uint32_t kReplay = 0x4dd2f4;     // 0: a race that is driven
constexpr uint32_t kCodes = 0x4dd2f8;
constexpr uint32_t kTrack = 0x4dd2fc;
constexpr uint32_t kFreeStyle = 0x4dd2e4; // 0 in the Simulation style
constexpr uint32_t kArcade = 0x4dd310;
constexpr uint32_t kCars = 0x4dd340; // people, opponents and traffic
constexpr uint32_t kPeople = 0x4dd344;
constexpr uint32_t kOpponents = 0x4dd348;

constexpr uint32_t kPlayers = 0x4dcde8; // pointers to the cars people drive

// Each track's record lap in the release's own FeData/pc/stats, in steps,
// by the race's number for it (1 is none). The player's files aren't asked:
// nothing says those records were driven fairly.
constexpr uint32_t kRecordLaps[] = {3168, 0, 5654, 7601, 6490, 8490, 6928, 10781, 7593};

// In a car's record.
constexpr uint32_t kSetup = 0x21c; // points to what was chosen for it, the car first
constexpr uint32_t kLapsRun = 0x230;
constexpr uint32_t kLapTimes = 0x238;  // 8, in steps
constexpr uint32_t kTopSpeeds = 0x258; // each lap's so far, 16.16 m/s
constexpr uint32_t kPlace = 0x278;
constexpr uint32_t kState = 0x280; // 2: finished
constexpr uint32_t kMaxLaps = 8;

// The race's own settings, facts as they are.
const std::map<std::string, uint32_t> &raceSettings() {
    static const std::map<std::string, uint32_t> kSettings = {
        {"race.skill", 0x4dd2e0},    {"race.type", 0x4dd2d8},        {"race.laps", 0x4dd2dc},
        {"race.track", kTrack},      {"race.opponents", kOpponents}, {"race.backward", 0x4dd308},
        {"race.mirrored", 0x4dd30c},
    };
    return kSettings;
}

} // namespace

bool isProgram(const std::string &program) {
    const std::string name = fs::toLower(program);
    return name == "nfs2sen.exe" || name == "nfs2sea.exe";
}

Progress::Progress(const x86::Cpu &cpu, const std::string &program)
    : _cpu(cpu), _shift(fs::toLower(program) == "nfs2sea.exe" ? kGlideShift : 0) {
}

const std::vector<std::string> &Progress::facts() {
    static const std::vector<std::string> kFacts = [] {
        std::vector<std::string> names = {
            "race.finished", "race.place", "race.top-speed",  "race.lap-record", "race.style",
            "race.traffic",  "race.car",   "tournament.cars", "knockout.won",
        };
        for (const auto &[name, address] : raceSettings())
            names.push_back(name);
        return names;
    }();
    return kFacts;
}

std::optional<int64_t> Progress::fact(const std::string &name) const {
    if (read(kKindOfPlay) != 0)
        return std::nullopt;
    if (name == "tournament.cars")
        return _tournamentCars;
    if (name == "knockout.won")
        return _knockoutWon;
    return raceFact(name);
}

std::optional<int64_t> Progress::raceFact(const std::string &name) const {
    const uint32_t at = _racing ? car() : 0;
    if (!at)
        return std::nullopt;
    if (const auto setting = raceSettings().find(name); setting != raceSettings().end())
        return read(setting->second);
    if (name == "race.finished")
        return _cpu.read32(at + kState) == 2;
    if (name == "race.place")
        return _cpu.read32(at + kPlace);
    if (name == "race.style") {
        if (read(kFreeStyle) == 0)
            return 0;
        return read(kArcade) == 1 ? 1 : 2;
    }
    if (name == "race.traffic")
        return int64_t(read(kCars)) - read(kPeople) - read(kOpponents);
    if (name == "race.car")
        return _cpu.read32(_cpu.read32(at + kSetup));
    if (name == "race.top-speed") {
        uint32_t fastest = 0;
        for (uint32_t lap = 0; lap < kMaxLaps; ++lap)
            fastest = std::max(fastest, _cpu.read32(at + kTopSpeeds + 4 * lap));
        return int64_t(double(fastest) / 0x10000 * 3.6);
    }
    if (name == "race.lap-record") {
        const uint32_t track = read(kTrack);
        if (track >= std::size(kRecordLaps))
            return std::nullopt;
        const uint32_t laps = std::min(_cpu.read32(at + kLapsRun), kMaxLaps);
        for (uint32_t lap = 0; lap < laps; ++lap)
            if (_cpu.read32(at + kLapTimes + 4 * lap) < kRecordLaps[track])
                return 1;
        return 0;
    }
    return std::nullopt;
}

void Progress::stepped() {
    _racing = read(kReplay) == 0;
    _tournamentCars = 0;
    _knockoutWon = false;
}

void Progress::cupWon(Cup cup, int cars) {
    if (cup == Cup::kTournament)
        _tournamentCars = cars;
    else
        _knockoutWon = true;
}

bool Progress::cheating() const {
    // A replay has the codes of the race it is of.
    return read(kReplay) == 0 && read(kCodes) != 0;
}

uint32_t Progress::car() const {
    return read(kPlayers);
}

} // namespace reluva::nfs::nfs2se
