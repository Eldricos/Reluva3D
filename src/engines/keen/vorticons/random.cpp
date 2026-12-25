// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/random.h"

#include <bit>

namespace reluva::keen::vorticons {

Random::Random(const Tables &tables, uint8_t place) : Random(tables, place, tables.addends[4], tables.addends[16]) {
}

Random::Random(const Tables &tables, int hour, int minute, int second, int hundredth)
    : Random(tables, uint8_t(hundredth), uint16_t((second << 8 | hundredth) ^ (hour << 8 | minute)),
             uint16_t(second << 8 | hundredth)) {
}

Random::Random(const Tables &tables, uint8_t place, uint16_t fifth, uint16_t last)
    : _numbers(tables.numbers), _place(place), _addends(tables.addends) {
    _addends[4] = fifth;
    _addends[16] = last;
    upTo(0xffff);
}

int Random::next() {
    return _numbers[++_place];
}

int Random::upTo(int most) {
    _addends[_first] = uint16_t(_addends[_first] + _addends[_second] + 1);
    _sum = uint16_t(_sum + _addends[_first]);
    _first = _first ? _first - 1 : _addends.size() - 1;
    _second = _second ? _second - 1 : _addends.size() - 1;
    const int value = _sum & (std::bit_ceil(uint32_t(most) + 1) - 1);
    return value > most ? value >> 1 : value;
}

std::array<uint16_t, 20> Random::sums() const {
    std::array<uint16_t, 20> out = {uint16_t((_first + 1) * 2), uint16_t((_second + 1) * 2), _sum};
    for (size_t i = 0; i < _addends.size(); ++i)
        out[i + 3] = _addends[i];
    return out;
}

} // namespace reluva::keen::vorticons
