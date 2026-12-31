// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/formats/scenario.h"

#include "common/bytes.h"

#include <algorithm>
#include <set>

namespace reluva::starcraft {

Error readStrings(std::span<const uint8_t> data, std::vector<std::string> &out) {
    out.clear();
    if (data.size() < 2)
        return Error::fail("it's cut short");
    const size_t count = readLE16(data.data());
    if (data.size() < 2 + count * 2)
        return Error::fail("its list is cut short");
    out.resize(count + 1);
    for (size_t i = 0; i < count; ++i) {
        const size_t at = readLE16(&data[2 + i * 2]);
        if (at < data.size()) {
            const std::span<const uint8_t> rest = data.subspan(at);
            out[i + 1].assign(rest.begin(), std::ranges::find(rest, uint8_t{0}));
        }
    }
    return Error::success();
}

std::string plainText(const std::string &text) {
    std::string out;
    for (const char c : text)
        if (uint8_t(c) >= ' ' || c == '\n')
            out.push_back(c);
    return out;
}

Error Scenario::open(std::span<const uint8_t> data) {
    *this = {};
    std::span<const uint8_t> names;
    std::set<std::string> found;
    std::set<int64_t> visited;
    std::vector<std::span<const uint8_t>> tileParts;
    int64_t at = 0;
    // A size may be negative, going back: protected maps do. Being at the same place twice would go on for ever.
    while (at >= 0 && at + 8 <= int64_t(data.size()) && visited.insert(at).second) {
        const std::string name(data.begin() + at, data.begin() + at + 4);
        const int64_t size = int32_t(readLE32(&data[size_t(at) + 4]));
        const size_t start = size_t(at) + 8;
        at += 8 + size;
        if (size <= 0)
            continue;
        const std::span<const uint8_t> part =
            data.subspan(start, size_t(std::min<int64_t>(size, int64_t(data.size() - start))));
        const auto is = [&](const char *wanted, size_t bytes) { return name == wanted && part.size() == bytes; };
        if (is("VER ", 2)) {
            version = readLE16(part.data());
        } else if (is("ERA ", 2)) {
            tileset = readLE16(part.data());
        } else if (is("DIM ", 4)) {
            width = readLE16(part.data());
            height = readLE16(&part[2]);
        } else if (is("OWNR", players.size())) {
            std::ranges::copy(part, players.begin());
        } else if (is("SPRP", 4)) {
            names = part;
        } else if (name == "STR ") {
            if (readStrings(part, texts))
                continue;
        } else if (name == "MTXM") {
            tileParts.push_back(part);
        } else if (name == "UNIT" && part.size() % 36 == 0) {
            for (size_t i = 0; i < part.size(); i += 36)
                units.push_back({readLE16(&part[i + 4]), readLE16(&part[i + 6]), readLE16(&part[i + 8]), part[i + 16]});
        } else if (name == "TRIG" || name == "MBRF") {
            const bool briefing = name == "MBRF";
            std::vector<Trigger> read;
            if (Error err = readTriggers(part, briefing, read))
                return err;
            std::vector<Trigger> &to = briefing ? briefings : triggers;
            to.insert(to.end(), read.begin(), read.end());
        } else {
            continue;
        }
        found.insert(name);
    }
    for (const char *needed : {"ERA ", "DIM ", "OWNR", "SPRP", "STR ", "MTXM"})
        if (!found.contains(needed))
            return Error::fail("the map has no " + std::string(needed, 4) + " section");
    if (width == 0 || height == 0 || width > 256 || height > 256)
        return Error::fail("the map's size is damaged");

    tiles.resize(size_t(width) * size_t(height));
    for (const std::span<const uint8_t> part : tileParts)
        for (size_t i = 0; i < std::min(tiles.size(), part.size() / 2); ++i)
            tiles[i] = readLE16(&part[i * 2]);
    const auto text = [&](size_t number) { return number < texts.size() ? texts[number] : std::string(); };
    this->name = text(readLE16(names.data()));
    description = text(readLE16(&names[2]));
    return Error::success();
}

int Scenario::count(Player kind) const {
    return int(std::ranges::count(players, uint8_t(kind)));
}

} // namespace reluva::starcraft
