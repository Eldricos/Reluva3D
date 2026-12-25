// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sith/host/episode_progress.h"

#include "common/fs.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace reluva::sith {

/** Where a program keeps what is read here. */
struct EpisodeProgress::Code {
    const char *program;
    uint32_t multiplayer;   ///< Not 0 in a multiplayer game.
    uint32_t player;        ///< The local player's number.
    uint32_t inventory;     ///< Player 0's first bin: a float.
    uint32_t playerSize;    ///< From one player's to the next's.
    uint32_t difficulty;    ///< 0 to 2.
    uint32_t episode;       ///< The episode being played.
    const char *firstLevel; ///< Its own episode's.
    uint32_t state;         ///< Which of the program's screens it is in.
    uint32_t levelRunning;  ///< 1 from when a level is ready until it is left.
    uint32_t powers;        ///< The force powers' bins, a bit each.
    uint32_t firstPower;    ///< The bin of its lowest bit.
    /** The powers a player is given for having all of one side's and nothing else. */
    std::vector<uint32_t> purePowers;
    std::vector<uint32_t> guns;
};

namespace {

constexpr uint32_t kBinSize = 24;
constexpr float kMastered = 4; // a power's highest rank, in items.dat

// Bins of items.dat.
constexpr uint32_t kSecretsFound = 70;
constexpr uint32_t kSecretsInLevel = 71;
constexpr uint32_t kBystandersKilled = 72; // a droid counts for half
constexpr uint32_t kFirstGoal = 100;
constexpr uint32_t kGoals = 5;    // the most a level has
constexpr uint32_t kGoalDone = 2; // a bit of the goal's value

// The episode in memory, as episode.jk has it (0x40fd50 in Mysteries of the Sith, 0x40dc50 in Jedi Knight).
constexpr uint32_t kSinglePlayer = 1; // its first field
constexpr uint32_t kSteps = 4;
constexpr uint32_t kStep = 8;
constexpr uint32_t kStepList = 12;
constexpr uint32_t kStepSize = 0x40;
constexpr uint32_t kMostSteps = 200;
// A step: its own number, what it is, its file, and the number of the step that follows it. A level lost goes on to
// another one instead, and so does the choice of a side when it is the dark one.
constexpr uint32_t kStepKind = 12;
constexpr uint32_t kStepFile = 16;
constexpr uint32_t kFileSize = 32;
constexpr uint32_t kStepNext = 0x38;
constexpr uint32_t kStepOther = 0x3c;
enum StepKind : uint32_t { kLevel = 0, kChoice = 2 }; // and 1, a cut scene

// The programs' screens, as their tables of them have them (0x57d4f0, and 0x525478 in Jedi Knight).
enum Screen : uint32_t {
    kPlay = 5,
    kPauseMenu = 6,
    kLevelEnd = 7,
    kPowers = 9, // the stars of a level spent
    kSide = 11,  // the same, as the player's side is settled
};
constexpr uint32_t kCutScenes[] = {1, 4, 8, 10, 13, 15};

} // namespace

EpisodeProgress::EpisodeProgress(const x86::Cpu &cpu, const std::string &program) : _cpu(cpu) {
    static const std::vector<Code> kPrograms = {
        {"JK.EXE",
         0x832628,
         0x83199c,
         0x8c4d28,
         0x13b4,
         0x8ee670,
         0x552b68,
         "01narshadda.jkl",
         0x552b88,
         0x552b94,
         // Bins 21 to 33, all but 29.
         0x1eff,
         21,
         {29, 34}, // Protection and Deadly Sight
         // The Bryar pistol, stormtrooper rifle, bowcaster, repeater, rail detonator and concussion rifle.
         {2, 3, 5, 6, 7, 9}},
        {"JKM.EXE",
         0x8d4d28,
         0x8d40a0,
         0x9aa028,
         0x13b4,
         0x9d3a10,
         0x5ad3f8,
         "s1l1_rebelbase.jkl",
         0x5ad418,
         0x5ad424,
         // Bins 21 to 39, all but 30 and 32.
         0x7f5ff,
         21,
         {},
         // The Bryar pistol, stormtrooper rifle, repeater, rail detonator, concussion rifle, Blastech and
         // carbonite gun.
         {122, 123, 126, 127, 129, 132, 140}},
    };
    for (const Code &code : kPrograms)
        if (fs::toLower(code.program) == fs::toLower(program))
            _code = &code;
}

const std::vector<std::string> &EpisodeProgress::facts() {
    static const std::vector<std::string> kFacts = {
        "difficulty", "level",      "levels-done", "side",   "secrets", "secrets-left", "bystanders", "powers",
        "mastered",   "pure-power", "guns",        "goal-1", "goal-2",  "goal-3",       "goal-4",     "goal-5"};
    return kFacts;
}

bool EpisodeProgress::inLevel() const {
    const uint32_t screen = _cpu.read32(_code->state);
    return (screen == kPlay || screen == kPauseMenu) && _cpu.read32(_code->levelRunning) == 1;
}

bool EpisodeProgress::playing() const {
    if (!_code || _loading || !_cpu.valid(_code->inventory, 1))
        return false;
    if (_cpu.read32(_code->multiplayer) || !ownEpisode())
        return false;
    const uint32_t screen = _cpu.read32(_code->state);
    return inLevel() || screen == kLevelEnd || screen == kPowers || screen == kSide ||
           std::find(std::begin(kCutScenes), std::end(kCutScenes), screen) != std::end(kCutScenes);
}

bool EpisodeProgress::ownEpisode() const {
    const uint32_t steps = _cpu.read32(_code->episode + kSteps);
    const uint32_t list = _cpu.read32(_code->episode + kStepList);
    if (_cpu.read32(_code->episode) != kSinglePlayer || !steps || steps > kMostSteps ||
        !_cpu.valid(list, steps * kStepSize))
        return false;
    for (uint32_t i = 0; i < steps; ++i)
        if (_cpu.read32(list + i * kStepSize + kStepKind) == kLevel)
            return fs::toLower(_cpu.string(list + i * kStepSize + kStepFile, kFileSize)) == _code->firstLevel;
    return false;
}

float EpisodeProgress::inventory(uint32_t bin) const {
    const uint32_t at = _code->inventory + _cpu.read32(_code->player) * _code->playerSize + bin * kBinSize;
    if (!_cpu.valid(at, 4))
        return 0;
    const uint32_t bits = _cpu.read32(at);
    float value = 0;
    std::memcpy(&value, &bits, sizeof value);
    return std::isfinite(value) ? value : 0;
}

std::optional<EpisodeProgress::Place> EpisodeProgress::place() const {
    const uint32_t steps = _cpu.read32(_code->episode + kSteps);
    const uint32_t list = _cpu.read32(_code->episode + kStepList);
    const uint32_t current = _cpu.read32(_code->episode + kStep);
    const auto stepNumbered = [&](uint32_t number) {
        uint32_t i = 0;
        while (i < steps && _cpu.read32(list + i * kStepSize) != number)
            ++i;
        return i;
    };
    // From the start as an episode that is won goes, down one side and then the other.
    std::optional<Place> choice; // where the sides part
    uint32_t darkStep = steps;
    Place place;
    uint32_t step = 0;
    for (uint32_t walked = 0; walked < 2 * steps; ++walked) {
        if (step >= steps) {
            if (!choice || place.side == 2)
                return std::nullopt;
            place = *choice;
            place.side = 2;
            step = darkStep;
            continue;
        }
        const uint32_t at = list + step * kStepSize;
        const uint32_t kind = _cpu.read32(at + kStepKind);
        place.inLevel = kind == kLevel;
        if (step == current)
            return place;
        place.levelsDone += place.inLevel;
        if (kind == kChoice) {
            choice = place;
            place.side = 1;
            darkStep = stepNumbered(_cpu.read32(at + kStepOther));
        }
        step = stepNumbered(_cpu.read32(at + kStepNext));
    }
    return std::nullopt;
}

std::optional<int64_t> EpisodeProgress::fact(const std::string &name) const {
    if (!playing())
        return std::nullopt;
    if (name == "difficulty")
        return int64_t(_cpu.read32(_code->difficulty)) + 1;
    if (name == "levels-done" || name == "level" || name == "side") {
        const std::optional<Place> at = place();
        if (!at || (name == "level" && !(inLevel() && at->inLevel)))
            return std::nullopt;
        return name == "side" ? at->side : at->levelsDone + (name == "level");
    }
    if (name == "bystanders")
        return int64_t(std::ceil(inventory(kBystandersKilled)));
    if (name == "powers" || name == "mastered") {
        const float least = name == "mastered" ? kMastered : 1;
        int64_t count = 0;
        for (uint32_t i = 0; i < 32; ++i)
            count += (_code->powers >> i & 1) && inventory(_code->firstPower + i) >= least;
        return count;
    }
    if (name == "pure-power")
        return std::any_of(_code->purePowers.begin(), _code->purePowers.end(),
                           [this](uint32_t bin) { return inventory(bin) > 0; });
    if (name == "guns")
        return std::count_if(_code->guns.begin(), _code->guns.end(),
                             [this](uint32_t bin) { return inventory(bin) > 0; });
    // The rest are of a level, and what the last one left isn't the next one's.
    if (!inLevel())
        return std::nullopt;
    if (name == "secrets")
        return int64_t(inventory(kSecretsFound));
    if (name == "secrets-left") {
        const auto all = int64_t(inventory(kSecretsInLevel));
        return all > 0 ? std::optional<int64_t>(all - int64_t(inventory(kSecretsFound))) : std::nullopt;
    }
    for (uint32_t goal = 0; goal < kGoals; ++goal)
        if (name == "goal-" + std::to_string(goal + 1))
            return (int64_t(inventory(kFirstGoal + goal)) & kGoalDone) != 0;
    return std::nullopt;
}

} // namespace reluva::sith
