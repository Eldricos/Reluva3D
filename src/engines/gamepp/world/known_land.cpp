// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/known_land.h"

#include <array>

namespace reluva::gamepp {

std::vector<uint8_t> clearOf(UnitRegister &units) {
    static constexpr std::array<uint8_t, 3> kClear{0, 127, 255};
    std::vector<uint8_t> out;
    out.reserve(size_t(units.columns()) * size_t(units.rows()));
    for (int32_t row = 0; row < units.rows(); ++row)
        for (int32_t column = 0; column < units.columns(); ++column)
            out.push_back(kClear[units.known(column, row)]);
    return out;
}

// By 0x68db40: each step is in whole numbers, and what's past the edges is 0.
Scene::Shade shadeOf(UnitRegister &units) {
    Scene::Shade out;
    if (!units.started())
        return out;
    const int32_t columns = units.columns();
    const int32_t rows = units.rows();
    const std::vector<uint8_t> clear = clearOf(units);
    const auto at = [&](int32_t column, int32_t row) {
        const bool isIn = column >= 0 && column < columns && row >= 0 && row < rows;
        return isIn ? int(clear[size_t(row) * size_t(columns) + size_t(column)]) : 0;
    };
    const auto across = [&](int32_t column, int32_t row) {
        return ((at(column - 1, row) + at(column + 1, row)) >> 1) + at(column, row);
    };
    out.columns = columns;
    out.rows = rows;
    out.least = units.least();
    const std::array<float, 2> most = units.most();
    out.cells = {float(columns) / (most[0] - out.least[0]), float(rows) / (most[1] - out.least[1])};
    out.light.reserve(clear.size());
    for (int32_t row = 0; row < rows; ++row)
        for (int32_t column = 0; column < columns; ++column) {
            const int beside = ((across(column, row - 1) >> 1) + (across(column, row + 1) >> 1)) >> 1;
            const int light = (beside + (across(column, row) >> 1)) >> 1;
            // As a colour, all of whose light is 127.
            out.light.push_back(float(light >> 1) / 127);
        }
    return out;
}

} // namespace reluva::gamepp
