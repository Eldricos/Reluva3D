// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Which scene the game makes for each place
// (docs/engines/scoobydoo/games/jinx/formats/mms-classes.md#mummyapplication-204-bytes-1-entry).

#include "engines/scoobydoo/game/places.h"

#include <array>
#include <vector>

namespace reluva::scoobydoo {

namespace {

// A place and the offsets in MummyApplication's entry of its scenes, in
// the order the stage's maker chooses among them (0x4027c0).
struct PlaceScenes {
    uint32_t place;
    std::array<uint8_t, 3> offsets;
    uint8_t count;
};

constexpr std::array<PlaceScenes, 38> kPlaces{{
    {1, {0xb0}, 1},        {2, {0xb4}, 1},        {3, {0x98}, 1},  {4, {0x9c}, 1},
    {5, {0x94}, 1},        {6, {0xa8}, 1},        {7, {0xac}, 1},  {8, {0x88}, 1},
    {9, {0x90}, 1},        {10, {0x8c}, 1},       {11, {0xa0}, 1}, {12, {0x00}, 1},
    {13, {0x08, 0x0c}, 2}, {14, {0x10}, 1},       {15, {0x14}, 1}, {16, {0x18, 0x1c}, 2},
    {17, {0x20}, 1},       {18, {0x2c, 0x30}, 2}, {19, {0x40}, 1}, {20, {0x24, 0x28}, 2},
    {21, {0x04}, 1},       {22, {0x34, 0x38}, 2}, {23, {0x3c}, 1}, {24, {0x44, 0x48}, 2},
    {25, {0x4c}, 1},       {26, {0x50}, 1},       {27, {0x60}, 1}, {28, {0x54, 0x58, 0x5c}, 3},
    {29, {0x64}, 1},       {31, {0x68}, 1},       {32, {0x78}, 1}, {33, {0x70, 0x74}, 2},
    {34, {0x6c}, 1},       {35, {0x7c}, 1},       {36, {0x80}, 1}, {37, {0x84}, 1},
    {38, {0xa4}, 1},       {51, {0xb8}, 1},
}};

// The save's flags and variables the choices test (formats/sav.md), named
// for the scene each picks: the souvenir stall without Joseph, the
// pyramid's scenes without Daphne, the empty boat dock once the stone is
// found, the dock with the pulley puzzle done, and the Sphinx's rear
// without Starry Skies.
constexpr uint32_t kWithoutJosephFlag = 86;
constexpr uint32_t kDaphneLostFlag = 78;
constexpr uint32_t kStoneFoundFlag = 2;
constexpr uint32_t kPulleyDoneVariable = 23;
constexpr uint32_t kStarryVariable = 22;
constexpr int32_t kWithoutStarry = 2;
constexpr uint32_t kHalfScarab = 0;
constexpr uint32_t kWholeScarab = 1;

const PlaceScenes *find(uint32_t place) {
    for (const PlaceScenes &p : kPlaces)
        if (p.place == place)
            return &p;
    return nullptr;
}

// Which of the place's scenes the maker makes (0x403a67, 0x4029ec,
// 0x402ba3, 0x402c88, 0x403494, 0x402d69, 0x402ecc, 0x403264).
size_t choose(uint32_t place, const ScenePlayer &game) {
    const bool scarab = game.hasItem(kHalfScarab) || game.hasItem(kWholeScarab);
    switch (place) {
    case 13:
        return game.flag(kWithoutJosephFlag) ? 1 : 0;
    case 16:
    case 18:
    case 20:
        return game.flag(kDaphneLostFlag) ? 1 : 0;
    case 22:
    case 24:
        return scarab ? 0 : 1;
    case 28:
        if (!scarab || game.flag(kStoneFoundFlag))
            return 2;
        return game.variable(kPulleyDoneVariable) != 0 ? 1 : 0;
    case 33:
        return game.variable(kStarryVariable) == kWithoutStarry ? 1 : 0;
    default:
        return 0;
    }
}

bool application(const ScriptFile &scripts, std::vector<uint8_t> &bytes) {
    for (size_t i = 0; i < scripts.entries().size(); ++i)
        if (scripts.classOf(i).name == "MummyApplication")
            return !scripts.read(i, bytes);
    return false;
}

int sceneAt(const ScriptFile &scripts, const std::vector<uint8_t> &bytes, size_t offset) {
    if (offset + 4 > bytes.size())
        return -1;
    const uint32_t value = uint32_t(bytes[offset]) | uint32_t(bytes[offset + 1]) << 8 |
                           uint32_t(bytes[offset + 2]) << 16 | uint32_t(bytes[offset + 3]) << 24;
    return scripts.reference(value);
}

} // namespace

int placeScene(const ScriptFile &scripts, uint32_t place, const ScenePlayer &game) {
    const PlaceScenes *p = find(place);
    std::vector<uint8_t> bytes;
    if (!p || !application(scripts, bytes))
        return -1;
    const size_t which = choose(place, game);
    return which < p->count ? sceneAt(scripts, bytes, p->offsets[which]) : -1;
}

std::optional<uint32_t> placeOf(const ScriptFile &scripts, size_t scene) {
    std::vector<uint8_t> bytes;
    if (!application(scripts, bytes))
        return std::nullopt;
    for (const PlaceScenes &p : kPlaces)
        for (uint8_t i = 0; i < p.count; ++i)
            if (sceneAt(scripts, bytes, p.offsets[i]) == int(scene))
                return p.place;
    return std::nullopt;
}

} // namespace reluva::scoobydoo
