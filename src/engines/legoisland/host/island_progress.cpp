// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legoisland/host/island_progress.h"

#include <algorithm>
#include <array>

namespace reluva::legoisland {

namespace {

// LEGO1.DLL's header: when it was linked, and its size in memory.
constexpr uint32_t kLinked = 0x33eff23c;
constexpr uint32_t kImageSize = 0x121000;

// From where it's loaded; its own addresses are these from 0x10000000.
constexpr uint32_t kGame = 0x101590; // a pointer (0x100b0110)

// In the program's object.
constexpr uint32_t kDriven = 0x88; // what the player walks or drives as (0x10015790)
constexpr uint32_t kState = 0x9c;  // (0x10015760)
constexpr uint32_t kGameSize = 0xa0;

// In the game's state: its parts, which character is played, and which act it is.
constexpr uint32_t kPartCount = 4; // 16 bits (0x1003b93a)
constexpr uint32_t kParts = 8;     // (0x1003b944)
constexpr uint32_t kCharacter = 0xc;
constexpr uint32_t kAct = 0x10; // from 0 (0x1003cc14)
constexpr uint32_t kStateSize = 0x14;
constexpr uint32_t kMostParts = 64;
constexpr uint32_t kLongestName = 32;

// Each kind of part, by its class's functions, whose first word a part has.
constexpr uint32_t kSecondAct = 0xd5438;
constexpr uint32_t kThirdAct = 0xd5138;
constexpr uint32_t kInformationCenter = 0xd93b0;
constexpr uint32_t kBuild = 0xd66e0; // each of the four builds (0x10025e45)

constexpr uint32_t kOutcome = 8;          // of the second and the third act
constexpr uint32_t kSecondActLost = 0x68; // (0x10051ccf)
constexpr uint32_t kGoodEnding = 2;       // of the third act (0x100730b1)
constexpr uint32_t kBadEnding = 3;        // (0x100730dc)
constexpr uint32_t kNameLetters = 0x78;   // the first is there once a player is registered (0x1003973b)
constexpr uint32_t kBuildName = 0x40;     // (0x10025e4b)
constexpr uint32_t kBuilt = 0x4d;         // a byte (0x100249bd)
constexpr uint32_t kPartSize = 0xb4;

constexpr uint32_t kCharacters = 5;
constexpr int64_t kRed = 3;

// A job, and where its part has a character's best score, 16 bits.
struct Job {
    const char *name;
    uint32_t part;
    uint32_t score;
    uint32_t each; // from one character's to the next's
};

constexpr std::array<Job, 5> kJobs = {{
    {"pizza", 0xd7408, 0x28, 0x20},  // (0x10039290, 0x10038404)
    {"towing", 0xd7fd8, 0x1c, 2},    // (0x1004cc4f)
    {"ambulance", 0xd72a0, 0x1a, 2}, // (0x100366c1)
    {"jetskirace", 0xd48c0, 0xc, 6}, // (0x10016280, 0x10016818)
    {"carrace", 0xd54c0, 0xc, 6},
}};

struct Build {
    const char *name;
    const char *part;
};

constexpr std::array<Build, 4> kBuilds = {{
    {"jetski", "LegoJetskiBuildState"},
    {"helicopter", "LegoCopterBuildState"},
    {"dunebuggy", "LegoDuneCarBuildState"},
    {"racecar", "LegoRaceCarBuildState"},
}};

// What the player can drive on the island, by its class's functions.
constexpr std::array<uint32_t, 8> kVehicles = {
    0xd55f0, // the skateboard
    0xd9810, // the bicycle
    0xd7090, // the motorcycle
    0xd71a8, // the ambulance
    0xd7ee0, // the tow truck
    0xd8fa0, // the dune buggy
    0xd9ed0, // the jet ski
    0xd40f8, // the helicopter
};

} // namespace

const std::vector<std::string> &IslandProgress::facts() {
    static const std::vector<std::string> kFacts = [] {
        std::vector<std::string> names = {"registered", "character", "act", "vehicle"};
        for (const Job &job : kJobs)
            names.emplace_back(job.name);
        for (const char *name : {"scored", "red", "scored-by-one", "red-by-one"})
            names.emplace_back(name);
        for (const Build &build : kBuilds)
            names.emplace_back(build.name);
        names.emplace_back("built");
        names.emplace_back("ending");
        return names;
    }();
    return kFacts;
}

uint32_t IslandProgress::state() const {
    if (!_cpu.valid(_dll, kImageSize))
        return 0;
    const uint32_t header = _dll + _cpu.read32(_dll + 0x3c);
    if (!_cpu.valid(header, 0x54) || _cpu.read32(header + 8) != kLinked || _cpu.read32(header + 0x50) != kImageSize)
        return 0;
    const uint32_t game = _cpu.read32(_dll + kGame);
    const uint32_t state = game && _cpu.valid(game, kGameSize) ? _cpu.read32(game + kState) : 0;
    return state && _cpu.valid(state, kStateSize) ? state : 0;
}

uint32_t IslandProgress::part(uint32_t dllOffset, const char *build) const {
    const uint32_t state = this->state();
    if (!state)
        return 0;
    const uint32_t count = std::min<uint32_t>(_cpu.read16(state + kPartCount), kMostParts);
    const uint32_t parts = _cpu.read32(state + kParts);
    if (!_cpu.valid(parts, count * 4))
        return 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t part = _cpu.read32(parts + i * 4);
        if (part && _cpu.valid(part, kPartSize) && _cpu.read32(part) == _dll + dllOffset &&
            (!build || _cpu.string(_cpu.read32(part + kBuildName), kLongestName) == build))
            return part;
    }
    return 0;
}

int64_t IslandProgress::score(size_t job, uint32_t character) const {
    const Job &j = kJobs[job];
    const uint32_t part = this->part(j.part);
    return part ? std::clamp<int64_t>(int16_t(_cpu.read16(part + j.score + character * j.each)), 0, kRed) : 0;
}

IslandProgress::Scores IslandProgress::scores() const {
    Scores all;
    for (uint32_t character = 0; character < kCharacters; ++character) {
        int64_t scored = 0;
        int64_t red = 0;
        for (size_t job = 0; job < kJobs.size(); ++job) {
            const int64_t score = this->score(job, character);
            scored += score > 0;
            red += score == kRed;
        }
        all.scored += scored;
        all.red += red;
        all.scoredByOne = std::max(all.scoredByOne, scored);
        all.redByOne = std::max(all.redByOne, red);
    }
    return all;
}

bool IslandProgress::built(const char *build) const {
    const uint32_t part = this->part(kBuild, build);
    return part && _cpu.read8(part + kBuilt) != 0;
}

int64_t IslandProgress::vehicle() const {
    const uint32_t driven = _cpu.read32(_cpu.read32(_dll + kGame) + kDriven);
    if (!driven || !_cpu.valid(driven, 4))
        return 0;
    const auto it = std::find(kVehicles.begin(), kVehicles.end(), _cpu.read32(driven) - _dll);
    return it == kVehicles.end() ? 0 : 1 + (it - kVehicles.begin());
}

int64_t IslandProgress::ending() const {
    const uint32_t second = part(kSecondAct);
    const uint32_t third = part(kThirdAct);
    const uint32_t outcome = third ? _cpu.read32(third + kOutcome) : 0;
    if (outcome == kGoodEnding)
        return 2;
    return outcome == kBadEnding || (second && _cpu.read32(second + kOutcome) == kSecondActLost) ? 1 : 0;
}

std::optional<int64_t> IslandProgress::fact(const std::string &name) const {
    const uint32_t state = this->state();
    if (!state)
        return std::nullopt;
    if (name == "registered") {
        const uint32_t center = part(kInformationCenter);
        return center && _cpu.read32(center + kNameLetters) != 0;
    }
    if (name == "character")
        return _cpu.read8(state + kCharacter);
    if (name == "act")
        return int64_t(_cpu.read32(state + kAct)) + 1;
    if (name == "vehicle")
        return vehicle();
    for (size_t job = 0; job < kJobs.size(); ++job)
        if (name == kJobs[job].name) {
            int64_t best = 0;
            for (uint32_t character = 0; character < kCharacters; ++character)
                best = std::max(best, score(job, character));
            return best;
        }
    if (name == "scored")
        return scores().scored;
    if (name == "red")
        return scores().red;
    if (name == "scored-by-one")
        return scores().scoredByOne;
    if (name == "red-by-one")
        return scores().redByOne;
    for (const Build &build : kBuilds)
        if (name == build.name)
            return built(build.part);
    if (name == "built")
        return std::count_if(kBuilds.begin(), kBuilds.end(), [this](const Build &b) { return built(b.part); });
    if (name == "ending")
        return ending();
    return std::nullopt;
}

} // namespace reluva::legoisland
