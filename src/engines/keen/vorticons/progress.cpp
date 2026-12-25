// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/progress.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::keen::vorticons {

namespace {

// Goes through a saved game's numbers in their order (0xaa94), for both ways.
template<typename Progress, typename Word, typename Long>
void eachNumber(Progress &progress, Word word, Long number) {
    word(progress.parts[0]);
    word(progress.parts[2]);
    word(progress.parts[3]);
    word(progress.pogo);
    word(progress.parts[1]);
    for (auto &key : progress.keys)
        word(key);
    for (auto &done : progress.done)
        word(done);
    word(progress.lives);
    word(progress.shots);
    number(progress.score);
    number(progress.mapX);
    number(progress.mapY);
    number(progress.mapViewX);
    number(progress.mapViewY);
    for (auto &city : progress.cities)
        word(city);
}

} // namespace

int Progress::citiesSaved() const {
    return int(std::ranges::count(cities, true));
}

std::vector<uint8_t> Progress::save() const {
    std::vector<uint8_t> out;
    const auto word = [&](int value) {
        out.push_back(uint8_t(value));
        out.push_back(uint8_t(value >> 8));
    };
    eachNumber(*this, word, [&](int32_t value) {
        word(int16_t(value));
        word(value >> 16);
    });
    // One more, which none of the programs uses.
    out.resize(kSize);
    return out;
}

bool Progress::load(std::span<const uint8_t> file, Progress &out) {
    if (file.size() != kSize)
        return false;
    size_t at = 0;
    const auto word = [&](auto &value) {
        value = std::remove_reference_t<decltype(value)>(int16_t(readLE16(&file[at])));
        at += 2;
    };
    eachNumber(out, word, [&](int32_t &value) {
        value = int32_t(readLE32(&file[at]));
        at += 4;
    });
    return true;
}

} // namespace reluva::keen::vorticons
