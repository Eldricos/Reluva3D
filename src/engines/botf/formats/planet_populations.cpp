// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/formats/planet_populations.h"

#include "common/bytes.h"

#include <string>

namespace reluva::botf {

namespace {

constexpr size_t kRowSize = 40;
constexpr int kSome = 310;
constexpr int kMuch = 620;

// The rows of planspac.bin or planboni.bin, by type and size.
Error readRows(const std::vector<uint8_t> &data, const char *file,
               std::map<std::pair<int, int>, std::array<int, 9>> &rows) {
    rows.clear();
    if (data.size() % kRowSize != 0)
        return Error::fail(std::string(file) + "'s size isn't rows of 40 bytes");
    for (size_t at = 0; at < data.size(); at += kRowSize) {
        // The key is big-endian: the type in its top byte, the size in the
        // next; then nine values, little-endian.
        std::array<int, 9> &row = rows[{data[at], data[at + 1]}];
        for (size_t i = 0; i < row.size(); ++i)
            row[i] = int(readLE32(&data[at + 4 + i * 4]));
    }
    return Error::success();
}

// A row's value by two bonus levels, or 0.
int lookUp(const std::map<std::pair<int, int>, std::array<int, 9>> &rows, int type, int size, int first, int second) {
    const auto it = rows.find({type, size});
    if (it == rows.end() || first < 0 || first > 2 || second < 0 || second > 2)
        return 0;
    return it->second[size_t(first * 3 + second)];
}

} // namespace

int bonusLevel(int value) {
    return value >= kMuch ? 2 : value >= kSome ? 1 : 0;
}

Error PlanetPopulations::load(const std::vector<uint8_t> &data) {
    return readRows(data, "planspac.bin", _rows);
}

int PlanetPopulations::maxPopulation(int type, int size, int growthLevel, int energyLevel) const {
    return lookUp(_rows, type, size, growthLevel, energyLevel);
}

Error PlanetBonuses::load(const std::vector<uint8_t> &data) {
    return readRows(data, "planboni.bin", _rows);
}

int PlanetBonuses::bonus(int type, int size, int foodLevel, int energyLevel) const {
    return lookUp(_rows, type, size, foodLevel, energyLevel);
}

bool PlanetBonuses::energyBonus(int type) {
    // Desert (2) and volcanic (7) worlds; the file's values for them rise
    // with the energy level, the others' with the food level.
    return type == 2 || type == 7;
}

} // namespace reluva::botf
