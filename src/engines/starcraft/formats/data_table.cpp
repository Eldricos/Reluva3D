// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/data_table.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::starcraft {

namespace {

using Column = DataTable::Column;

// The columns' sizes are by the lists StarCraft.exe loads each table with (0x446230): 0x4f9170.
constexpr Column kUnits[] = {
    {"flingy", 1, 228},
    {"subunit", 2, 228},
    {nullptr, 2, 228},
    {nullptr, 2, 96, 106},
    {nullptr, 4, 228},
    {nullptr, 1, 228},
    {"has shields", 1, 228},
    {"shields", 2, 228},
    {"hit points", 4, 228}, // in 256ths
    {nullptr, 1, 228},
    {nullptr, 1, 228},
    {nullptr, 1, 228},
    {nullptr, 1, 228},
    {nullptr, 1, 228},
    {nullptr, 1, 228},
    {nullptr, 1, 228},
    {nullptr, 1, 228},
    {"ground weapon", 1, 228},
    {"ground hits", 1, 228},
    {"air weapon", 1, 228},
    {"air hits", 1, 228},
    {nullptr, 1, 228},
    {"flags", 4, 228},
    {nullptr, 1, 228},
    {"sight", 1, 228},
    {"armour upgrade", 1, 228},
    {nullptr, 1, 228},
    {"armour", 1, 228},
    {nullptr, 1, 228},
    {"ready sound", 2, 106},
    {nullptr, 2, 228},
    {nullptr, 2, 228},
    {nullptr, 2, 106},
    {nullptr, 2, 106},
    {nullptr, 2, 106},
    {nullptr, 2, 106},
    {"editor size", 2, 228, 0, 2},
    {nullptr, 2, 96, 106, 2},
    {nullptr, 2, 228, 0, 4},
    {"portrait", 2, 228},
    {"minerals", 2, 228},
    {"gas", 2, 228},
    {"build time", 2, 228},
    {nullptr, 2, 228},
    {nullptr, 1, 228},
    {"supply given", 1, 228},
    {"supply used", 1, 228},
    {nullptr, 1, 228},
    {nullptr, 1, 228},
    {"build score", 2, 228},
    {"destroy score", 2, 228},
    {nullptr, 2, 228},
    {nullptr, 1, 228},
    {nullptr, 2, 228},
};
// 0x4f9520
constexpr Column kWeapons[] = {
    {"name", 2, 130},  {"flingy", 4, 130},   {nullptr, 1, 130},  {nullptr, 2, 130}, {"least range", 4, 130},
    {"range", 4, 130}, {"upgrade", 1, 130},  {nullptr, 1, 130},  {nullptr, 1, 130}, {nullptr, 1, 130},
    {nullptr, 1, 130}, {nullptr, 2, 130},    {nullptr, 2, 130},  {nullptr, 2, 130}, {"damage", 2, 130},
    {"bonus", 2, 130}, {"cooldown", 1, 130}, {"factor", 1, 130}, {nullptr, 1, 130}, {nullptr, 1, 130},
    {nullptr, 1, 130}, {nullptr, 1, 130},    {nullptr, 2, 130},  {"icon", 2, 130},
};
// 0x4eb6b0
constexpr Column kFlingy[] = {
    {"sprite", 2, 209}, {nullptr, 4, 209}, {nullptr, 2, 209}, {nullptr, 4, 209},
    {nullptr, 1, 209},  {nullptr, 1, 209}, {nullptr, 1, 209},
};
// 0x4f4228
constexpr Column kSprites[] = {
    {"image", 2, 517}, {nullptr, 1, 387, 130}, {nullptr, 1, 517},
    {nullptr, 1, 517}, {nullptr, 1, 387, 130}, {nullptr, 1, 387, 130},
};
// 0x4f23d0
constexpr Column kImages[] = {
    {"picture", 4, 999},        {nullptr, 1, 999},          {nullptr, 1, 999},         {nullptr, 1, 999},
    {nullptr, 1, 999},          {nullptr, 1, 999},          {nullptr, 1, 999},         {"script", 4, 999},
    {"shields", 4, 999},        {"attack places", 4, 999},  {"damage places", 4, 999}, {"special places", 4, 999},
    {"landing places", 4, 999}, {"lifting places", 4, 999},
};
// 0x4f9408
constexpr Column kUpgrades[] = {
    {"minerals", 2, 61}, {"more minerals", 2, 61}, {"gas", 2, 61},    {"more gas", 2, 61},
    {"time", 2, 61},     {"more time", 2, 61},     {nullptr, 2, 61},  {"icon", 2, 61},
    {"name", 2, 61},     {"race", 1, 61},          {"levels", 1, 61}, {nullptr, 1, 61},
};
// 0x4f8970
constexpr Column kTechnologies[] = {
    {"minerals", 2, 44}, {"gas", 2, 44},  {"time", 2, 44}, {"energy", 2, 44}, {nullptr, 2, 44}, {nullptr, 2, 44},
    {"icon", 2, 44},     {"name", 2, 44}, {"race", 1, 44}, {nullptr, 1, 44},  {nullptr, 1, 44},
};
// 0x4f3348
constexpr Column kOrders[] = {
    {"name", 2, 189},  {nullptr, 1, 189}, {nullptr, 1, 189}, {nullptr, 1, 189}, {nullptr, 1, 189},
    {nullptr, 1, 189}, {nullptr, 1, 189}, {nullptr, 1, 189}, {nullptr, 1, 189}, {nullptr, 1, 189},
    {nullptr, 1, 189}, {nullptr, 1, 189}, {nullptr, 1, 189}, {nullptr, 1, 189}, {nullptr, 1, 189},
    {nullptr, 1, 189}, {nullptr, 2, 189}, {nullptr, 2, 189}, {nullptr, 1, 189},
};
// 0x4f4098
constexpr Column kSounds[] = {
    {"file", 4, 1144}, {nullptr, 1, 1144}, {nullptr, 1, 1144}, {nullptr, 2, 1144}, {nullptr, 1, 1144},
};
// 0x4f3710
constexpr Column kPortraits[] = {
    {"idle", 4, 110}, {"talking", 4, 110}, {nullptr, 1, 110}, {nullptr, 1, 110}, {nullptr, 1, 110}, {nullptr, 1, 110},
};
// 0x4f29e0
constexpr Column kMaps[] = {{"folder", 4, 65}};

struct Kind {
    const char *name;
    std::span<const Column> columns;
};
constexpr Kind kKinds[] = {
    {"units", kUnits},    {"weapons", kWeapons},    {"flingy", kFlingy},         {"sprites", kSprites},
    {"images", kImages},  {"upgrades", kUpgrades},  {"techdata", kTechnologies}, {"orders", kOrders},
    {"sfxdata", kSounds}, {"portdata", kPortraits}, {"mapdata", kMaps},
};

size_t sizeOf(const Column &column) {
    return size_t{column.bytes} * column.rows * column.each;
}

} // namespace

std::vector<std::string> DataTable::kinds() {
    std::vector<std::string> out;
    for (const Kind &kind : kKinds)
        out.emplace_back(kind.name);
    return out;
}

Error DataTable::open(std::string_view kind, std::span<const uint8_t> data) {
    *this = {};
    const auto *const found = std::ranges::find(kKinds, kind, &Kind::name);
    if (found == std::end(kKinds))
        return Error::fail("there's no table of " + std::string(kind));
    size_t size = 0;
    for (const Column &column : found->columns)
        size += sizeOf(column);
    if (data.size() != size)
        return Error::fail("the table of " + std::string(kind) + " isn't the 1.05 patch's");
    _columns = found->columns;
    _data.assign(data.begin(), data.end());
    return Error::success();
}

size_t DataTable::rows() const {
    return _columns.empty() ? 0 : _columns[0].rows;
}

uint32_t DataTable::value(size_t column, size_t row, size_t which) const {
    if (column >= _columns.size())
        return 0;
    const Column &wanted = _columns[column];
    if (row < wanted.first || row - wanted.first >= wanted.rows || which >= wanted.each)
        return 0;
    size_t at = ((row - wanted.first) * wanted.each + which) * wanted.bytes;
    for (const Column &before : _columns.first(column))
        at += sizeOf(before);
    const uint8_t *number = &_data[at];
    return wanted.bytes == 1 ? *number : wanted.bytes == 2 ? readLE16(number) : readLE32(number);
}

uint32_t DataTable::value(std::string_view column, size_t row) const {
    for (size_t i = 0; i < _columns.size(); ++i)
        if (_columns[i].name && column == _columns[i].name)
            return value(i, row);
    return 0;
}

} // namespace reluva::starcraft
