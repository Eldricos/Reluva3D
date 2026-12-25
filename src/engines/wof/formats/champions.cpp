// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/formats/champions.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::wof {

namespace {

constexpr size_t kHeader = 2;
constexpr size_t kPlaceBytes = kLongestChampion + 2 + 4;

} // namespace

Error readChampions(std::span<const uint8_t> file, std::vector<Champion> &out) {
    const size_t count = file.size() < kHeader ? kChampions + 1 : readLE16(file.data());
    if (count > kChampions || file.size() < kHeader + count * kPlaceBytes)
        return Error::fail("This isn't a whole list of champions (cut short or damaged)");
    std::vector<Champion> champions(count);
    for (size_t i = 0; i < count; ++i) {
        const auto place = file.subspan(kHeader + i * kPlaceBytes, kPlaceBytes);
        const auto name = place.first(kLongestChampion);
        champions[i].name.assign(name.begin(), std::find(name.begin(), name.end(), uint8_t(0)));
        champions[i].visits = int16_t(readLE16(&place[kLongestChampion]));
        champions[i].winnings = int32_t(readLE32(&place[kLongestChampion + 2]));
    }
    out = std::move(champions);
    return Error::success();
}

std::vector<uint8_t> writeChampions(std::span<const Champion> champions) {
    const size_t count = std::min(champions.size(), kChampions);
    std::vector<uint8_t> file(kHeader + kChampions * kPlaceBytes, 0);
    writeLE16(file.data(), uint16_t(count));
    for (size_t i = 0; i < kChampions; ++i) {
        uint8_t *place = &file[kHeader + i * kPlaceBytes];
        if (i >= count) {
            // As in a list the game has just made (0x4515).
            std::fill_n(place, kLongestChampion, uint8_t(' '));
            continue;
        }
        const Champion &champion = champions[i];
        std::copy_n(champion.name.begin(), std::min(champion.name.size(), kLongestChampion), place);
        writeLE16(place + kLongestChampion, uint16_t(champion.visits));
        writeLE32(place + kLongestChampion + 2, uint32_t(champion.winnings));
    }
    return file;
}

} // namespace reluva::wof
