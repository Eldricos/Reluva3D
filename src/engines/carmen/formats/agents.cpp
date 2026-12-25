// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/agents.h"

#include "common/bytes.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

constexpr size_t kCount = 2;
constexpr size_t kName = 20;
constexpr size_t kAgent = kName + 3;

char small(char letter) {
    return letter >= 'A' && letter <= 'Z' ? char(letter + ('a' - 'A')) : letter;
}

// How many records there are, each of `size` bytes, or an error if the file isn't one of them.
Error readCount(std::span<const uint8_t> data, size_t size, size_t &out) {
    if (data.size() != kCount + size * kMostAgents)
        return Error::fail("It isn't the size it should be");
    out = readLE16(data.data());
    return out > size_t(kMostAgents) ? Error::fail("It has more names than there's room for") : Error::success();
}

Error readName(std::span<const uint8_t> data, std::string &out) {
    const auto field = data.first(kName);
    const auto end = std::ranges::find(field, uint8_t(0));
    if (end == field.begin() || end == field.end())
        return Error::fail("One of its names is damaged");
    out.assign(field.begin(), end);
    return Error::success();
}

void writeName(std::string_view name, std::span<uint8_t> out) {
    std::ranges::copy(name.substr(0, size_t(kLongestName)), out.begin());
}

} // namespace

bool sameName(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, {}, small, small);
}

bool nameBefore(std::string_view a, std::string_view b) {
    return std::ranges::lexicographical_compare(a, b, {}, small, small);
}

Error readRoster(std::span<const uint8_t> data, std::vector<Agent> &out) {
    size_t count = 0;
    if (Error err = readCount(data, kAgent, count))
        return err;
    std::vector<Agent> agents(count);
    for (size_t i = 0; i < count; ++i) {
        const auto record = data.subspan(kCount + i * kAgent, kAgent);
        Agent &agent = agents[i];
        if (Error err = readName(record, agent.name))
            return err;
        agent.rank = record[kName];
        agent.cases = record[kName + 1];
        agent.saved = record[kName + 2];
        if (agent.rank >= kRanks)
            return Error::fail("One of its agents has a rank there isn't");
    }
    out = std::move(agents);
    return Error::success();
}

std::vector<uint8_t> writeRoster(const std::vector<Agent> &agents) {
    std::vector<uint8_t> out(kCount + kAgent * kMostAgents);
    const size_t count = std::min(agents.size(), size_t(kMostAgents));
    writeLE16(out.data(), uint16_t(count));
    for (size_t i = 0; i < count; ++i) {
        const auto record = std::span(out).subspan(kCount + i * kAgent, kAgent);
        writeName(agents[i].name, record);
        record[kName] = agents[i].rank;
        record[kName + 1] = agents[i].cases;
        record[kName + 2] = agents[i].saved;
    }
    return out;
}

Error readFame(std::span<const uint8_t> data, std::vector<std::string> &out) {
    size_t count = 0;
    if (Error err = readCount(data, kName, count))
        return err;
    std::vector<std::string> names(count);
    for (size_t i = 0; i < count; ++i)
        if (Error err = readName(data.subspan(kCount + i * kName, kName), names[i]))
            return err;
    out = std::move(names);
    return Error::success();
}

std::vector<uint8_t> writeFame(const std::vector<std::string> &names) {
    std::vector<uint8_t> out(kCount + kName * kMostAgents);
    const size_t count = std::min(names.size(), size_t(kMostAgents));
    writeLE16(out.data(), uint16_t(count));
    for (size_t i = 0; i < count; ++i)
        writeName(names[i], std::span(out).subspan(kCount + i * kName, kName));
    return out;
}

} // namespace reluva::carmen
