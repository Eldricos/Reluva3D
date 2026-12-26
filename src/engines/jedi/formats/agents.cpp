// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/agents.h"

#include "common/bytes.h"

#include <algorithm>
#include <string>

namespace reluva::jedi {

namespace {

constexpr std::array<uint8_t, 5> kHeader = {'P', 'C', 'F', 0x12, 14}; // the last, how many there can be
constexpr size_t kNameSize = 0x20;

// What's carried at the start of a mission: a byte for each thing, 0xff for
// one that's there, and two more; and a number for each supply.
constexpr size_t kWeapon = size_t(Thing::kCount);
constexpr size_t kLives = kWeapon + 1;
constexpr size_t kThingsSize = kLives + 1;
constexpr size_t kSuppliesSize = size_t(Supply::kCount) * 4;

} // namespace

// 0x18421
Agent::Agent() {
    setCarried(1, Belongings::first());
}

Agent::Agent(std::span<const uint8_t, kSize> bytes) {
    std::ranges::copy(bytes, _bytes.begin());
}

std::string Agent::name() const {
    const auto end = std::find(_bytes.begin(), _bytes.begin() + kNameSize, uint8_t(0));
    return {_bytes.begin(), end};
}

// 0x8ffe0
void Agent::start(std::string_view name) {
    std::fill_n(_bytes.begin(), kNameSize, uint8_t(0));
    std::ranges::copy(name.substr(0, kNameSize - 1), _bytes.begin());
    setNumber(kMission, 1);
    setNumber(kReached, 1);
    std::fill_n(_bytes.begin() + kDifficulty + 1, kMissions, uint8_t(Difficulty::kMedium));
}

// 0x2f678
Belongings Agent::carried() const {
    Belongings out;
    const size_t which = size_t(std::clamp(mission(), 1, kMissions) - 1);
    const size_t things = kThings + which * kThingsSize;
    for (size_t i = 0; i < out.things.size(); ++i)
        out.things[i] = _bytes[things + i] != 0;
    out.weapon = _bytes[things + kWeapon];
    out.lives = _bytes[things + kLives];
    for (size_t i = 0; i < out.supplies.size(); ++i)
        out.supplies[i] = number(kSupplies + which * kSuppliesSize + i * 4);
    return out;
}

// 0x2f504
void Agent::setCarried(int mission, const Belongings &carried) {
    const size_t which = size_t(mission - 1);
    const size_t things = kThings + which * kThingsSize;
    for (size_t i = 0; i < carried.things.size(); ++i)
        _bytes[things + i] = carried.things[i] ? 0xff : 0;
    _bytes[things + kWeapon] = uint8_t(carried.weapon);
    _bytes[things + kLives] = uint8_t(carried.lives);
    for (size_t i = 0; i < carried.supplies.size(); ++i)
        setNumber(kSupplies + which * kSuppliesSize + i * 4, carried.supplies[i]);
}

// 0x1999c, 0x1980d, 0x184ba. The last one, too, makes the next one reached.
void Agent::finishMission(const Belongings &carried) {
    const int done = mission();
    _bytes[kDifficulty + size_t(done)] = _bytes[kDifficulty];
    setReached(std::max(reached(), done + 1));
    setMission(std::min(done + 1, kMissions));
    if (done < kMissions)
        setCarried(done + 1, carried);
}

// 0x90312. What the agent had at each mission stays.
void Agent::remove() {
    _bytes[0] = 0;
    setNumber(kMission, 0);
    setNumber(kReached, 0);
    std::fill_n(_bytes.begin() + kDifficulty + 1, kMissions, uint8_t(Difficulty::kMedium));
}

int Agent::number(size_t at) const {
    return int(readLE32(&_bytes[at]));
}

void Agent::setNumber(size_t at, int value) {
    writeLE32(&_bytes[at], uint32_t(value));
}

Difficulty Agent::difficultyAt(size_t at) const {
    return Difficulty(std::min(int(_bytes[at]), int(Difficulty::kHard)));
}

// 0x1872c, which makes a new file if it can't be read
Error parseAgents(const std::vector<uint8_t> &data, Agents &out) {
    if (data.size() < kHeader.size() || !std::equal(kHeader.begin(), kHeader.end(), data.begin()))
        return Error::fail("not a file of agents");
    if (data.size() < kHeader.size() + out.size() * Agent::kSize)
        return Error::fail(std::to_string(data.size()) + " bytes, too few for 14 agents");
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = Agent(std::span<const uint8_t, Agent::kSize>(&data[kHeader.size() + i * Agent::kSize], Agent::kSize));
    return Error::success();
}

std::vector<uint8_t> encodeAgents(const Agents &agents) {
    std::vector<uint8_t> out(kHeader.begin(), kHeader.end());
    for (const Agent &agent : agents)
        out.insert(out.end(), agent.bytes().begin(), agent.bytes().end());
    return out;
}

} // namespace reluva::jedi
