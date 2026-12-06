// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/formats/ship_classes.h"

#include "common/bytes.h"
#include "common/text.h"

#include <cmath>
#include <cstring>

namespace reluva::botf {

namespace {

constexpr size_t kClassSize = 288;
constexpr size_t kTechSize = 16;
constexpr int kNone = 0xFFFF; // shiptech.sst's "replaces no class"

std::string field(const uint8_t *at, size_t size) {
    size_t n = 0;
    while (n < size && at[n] != 0)
        ++n;
    // The game pads some names with spaces ("Outpost ").
    while (n > 0 && at[n - 1] == ' ')
        --n;
    return text::windows1252ToUtf8(std::string_view(reinterpret_cast<const char *>(at), n));
}

double readDouble(const uint8_t *at) {
    const uint64_t bits = readLE64(at);
    double d = 0;
    std::memcpy(&d, &bits, sizeof d);
    return d;
}

} // namespace

Error ShipClasses::load(const std::vector<uint8_t> &list, const std::vector<uint8_t> &tech) {
    _classes.clear();
    if (list.size() % kClassSize || tech.size() % kTechSize)
        return Error::fail("shiplist.sst or shiptech.sst isn't whole records");
    std::vector<ShipClass> classes(list.size() / kClassSize);
    for (size_t i = 0; i < classes.size(); ++i) {
        const uint8_t *r = &list[i * kClassSize];
        ShipClass &c = classes[i];
        c.number = int(i);
        c.name = field(r, 40);
        c.className = field(r + 40, 44);
        c.model = field(r + 88, 14);
        c.role = ShipRole(readLE16(r + 104));
        c.beams = int(readLE32(r + 112));
        c.beamDamage = int(readLE32(r + 120));
        c.torpedoes = int(readLE32(r + 132));
        c.torpedoDamage = int(readLE32(r + 140));
        c.shields = int(readLE32(r + 148));
        c.hitPoints = int(readLE32(r + 168));
        c.range = int(std::lround(readDouble(r + 260)));
        c.speed = int(std::lround(readDouble(r + 268)));
        c.race = readLE16(r + 280);
        c.buildCost = readLE16(r + 284);
        c.maintenance = readLE16(r + 286);
    }
    // shiptech.sst's records name their class 4 bytes in.
    for (size_t at = 0; at < tech.size(); at += kTechSize) {
        const size_t number = readLE16(&tech[at + 4]);
        if (number >= classes.size())
            continue;
        ShipClass &c = classes[number];
        const int upgradeOf = readLE16(&tech[at + 6]);
        c.upgradeOf = upgradeOf == kNone ? -1 : upgradeOf;
        for (size_t f = 0; f < c.levels.size(); ++f)
            c.levels[f] = tech[at + 8 + f];
    }
    _classes = std::move(classes);
    return Error::success();
}

const ShipClass *ShipClasses::find(int number) const {
    if (number < 0 || size_t(number) >= _classes.size())
        return nullptr;
    return &_classes[size_t(number)];
}

} // namespace reluva::botf
