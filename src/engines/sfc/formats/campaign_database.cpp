// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sfc/formats/campaign_database.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>

namespace reluva::sfc {

namespace {

constexpr char kCharacterClass[] = ".?AVtServCharacter@@";
constexpr size_t kClassLength = sizeof kCharacterClass - 1;
constexpr uint32_t kLongestName = 64;

uint32_t word(const std::vector<uint8_t> &d, size_t at) {
    return readLE32(d.data() + at);
}

void setWord(std::vector<uint8_t> &d, size_t at, uint32_t v) {
    writeLE32(d.data() + at, v);
}

// A string as the records keep one: its length, then its letters, all
// printable; its length, or -1 if there isn't one at `at` before `end`.
int64_t stringAt(const std::vector<uint8_t> &d, size_t at, size_t end) {
    if (at + 4 > end)
        return -1;
    const uint32_t n = word(d, at);
    if (n > kLongestName || at + 4 + n > end)
        return -1;
    for (size_t i = 0; i < n; ++i)
        if (d[at + 4 + i] < 0x20 || d[at + 4 + i] > 0x7e)
            return -1;
    return n;
}

} // namespace

Error CampaignDatabase::read(std::vector<uint8_t> data) {
    _data = std::move(data);
    _commander.clear();
    _nextMission.clear();
    int found = 0;
    const auto *begin = _data.data();
    const auto *end = begin + _data.size();
    for (const uint8_t *p = begin; (p = std::search(p, end, kCharacterClass, kCharacterClass + kClassLength)) != end;
         ++p) {
        const size_t cls = size_t(p - begin);
        // Before its class's name: two copies of the record's size, which
        // counts from the first of them, and the name's length.
        if (cls < 12 || word(_data, cls - 4) != kClassLength || word(_data, cls - 12) != word(_data, cls - 8))
            continue;
        const size_t recordEnd = cls - 8 + word(_data, cls - 8);
        if (recordEnd > _data.size())
            continue;
        // The player's is the record that holds its name twice: the second
        // time two words before the next mission, a string and a number.
        for (size_t at = cls + kClassLength; at + 4 < recordEnd; ++at) {
            const int64_t n = stringAt(_data, at, recordEnd);
            // A name of one letter would be found again by chance.
            if (n < 2)
                continue;
            const size_t field = 4 + size_t(n);
            const auto first = _data.begin() + std::ptrdiff_t(at);
            const auto again = std::search(first + std::ptrdiff_t(field), _data.begin() + std::ptrdiff_t(recordEnd),
                                           first, first + std::ptrdiff_t(field));
            if (again == _data.begin() + std::ptrdiff_t(recordEnd))
                continue;
            const size_t mission = size_t(again - _data.begin()) + field + 8;
            const int64_t m = stringAt(_data, mission, recordEnd);
            if (m < 0 || mission + 4 + size_t(m) + 4 > recordEnd || at + field + 8 > recordEnd)
                continue;
            ++found;
            _sizes = cls - 12;
            _prestige = at + field + 4;
            _mission = mission;
            _commander.assign(reinterpret_cast<const char *>(&_data[at + 4]), size_t(n));
            _nextMission.assign(reinterpret_cast<const char *>(&_data[mission + 4]), size_t(m));
            break;
        }
    }
    if (found == 0)
        return Error::fail("no player's record found");
    if (found > 1)
        return Error::fail("more than one record looks like the player's");
    return Error::success();
}

int32_t CampaignDatabase::prestige() const {
    return int32_t(word(_data, _prestige));
}

uint32_t CampaignDatabase::nextMissionValue() const {
    return word(_data, _mission + 4 + _nextMission.size());
}

void CampaignDatabase::setPrestige(int32_t prestige) {
    setWord(_data, _prestige, uint32_t(prestige));
}

void CampaignDatabase::setNextMission(const std::string &script, uint32_t value) {
    std::vector<uint8_t> field(4 + script.size() + 4);
    setWord(field, 0, uint32_t(script.size()));
    std::memcpy(field.data() + 4, script.data(), script.size());
    setWord(field, 4 + script.size(), value);
    const size_t oldSize = 4 + _nextMission.size() + 4;
    const auto at = _data.begin() + std::ptrdiff_t(_mission);
    _data.erase(at, at + std::ptrdiff_t(oldSize));
    _data.insert(_data.begin() + std::ptrdiff_t(_mission), field.begin(), field.end());
    const uint32_t size = word(_data, _sizes) + uint32_t(field.size()) - uint32_t(oldSize);
    setWord(_data, _sizes, size);
    setWord(_data, _sizes + 4, size);
    _nextMission = script;
}

} // namespace reluva::sfc
