// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/scores.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::keen::vorticons {

namespace {

// Where each list is in the file (0xaafe is its start in memory).
constexpr size_t kNames = 112;
constexpr size_t kNameSize = Scores::kLongestName + 1;
// Each part's list, in the order of Progress::parts.
constexpr std::array<size_t, 4> kParts = {28, 42, 70, 56};
constexpr size_t kCities = 84;

} // namespace

size_t Scores::placeOf(int32_t score) const {
    size_t place = 0;
    while (place < kCount && score <= entries[place].score)
        ++place;
    return place;
}

void Scores::insert(size_t place, Entry entry) {
    if (place >= kCount)
        return;
    std::move_backward(entries.begin() + ptrdiff_t(place), entries.end() - 1, entries.end());
    entries[place] = std::move(entry);
}

std::vector<uint8_t> Scores::save() const {
    std::vector<uint8_t> out(kSize);
    const auto word = [&](size_t at, int value) {
        out[at] = uint8_t(value);
        out[at + 1] = uint8_t(value >> 8);
    };
    for (size_t i = 0; i < kCount; ++i) {
        const Entry &entry = entries[i];
        word(i * 4, entry.score & 0xffff);
        word(i * 4 + 2, entry.score >> 16);
        for (size_t part = 0; part < kParts.size(); ++part)
            word(kParts[part] + i * 2, entry.parts[part]);
        word(kCities + i * 2, entry.cities);
        const size_t length = std::min(entry.name.size(), kLongestName);
        std::copy_n(entry.name.begin(), length, out.begin() + ptrdiff_t(kNames + i * kNameSize));
    }
    return out;
}

bool Scores::load(std::span<const uint8_t> file, Scores &out) {
    if (file.size() != kSize && file.size() != kSize - 1)
        return false;
    for (size_t i = 0; i < kCount; ++i) {
        Entry &entry = out.entries[i];
        entry.score = int32_t(readLE32(&file[i * 4]));
        for (size_t part = 0; part < kParts.size(); ++part)
            entry.parts[part] = readLE16(&file[kParts[part] + i * 2]) != 0;
        entry.cities = int16_t(readLE16(&file[kCities + i * 2]));
        const auto name = file.subspan(kNames + i * kNameSize, kLongestName);
        entry.name.assign(name.begin(), std::ranges::find(name, uint8_t(0)));
    }
    return true;
}

} // namespace reluva::keen::vorticons
