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

} // namespace

// 0x18421. The rest of the bytes that aren't 0 are what the first mission
// is started with, which a later one's end leaves for the next.
Agent::Agent() {
    constexpr size_t kBelongings = 0x37;
    constexpr size_t kSupplies = 0x1f7;
    for (const size_t i : {0, 2, 6})
        _bytes[kBelongings + i] = 0xff;
    _bytes[kBelongings + 30] = 1;
    _bytes[kBelongings + 31] = 3;
    setNumber(kSupplies, 100);
    setNumber(kSupplies + 28, 100);
    setNumber(kSupplies + 32, 100);
    setNumber(kSupplies + 36, 0x20000);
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

// 0x1999c, 0x1980d. The last one, too, makes the next one reached.
void Agent::finishMission() {
    const int done = mission();
    _bytes[kDifficulty + size_t(done)] = _bytes[kDifficulty];
    setReached(std::max(reached(), done + 1));
    setMission(std::min(done + 1, kMissions));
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
