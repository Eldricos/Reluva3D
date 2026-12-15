// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the Sparkal engine's tests share: SimCity 2000 cities built in the
// tests, packed as the game's files are.

#pragma once

#include "common/bytes.h"
#include "engines/sparkal/formats/sc2.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace reluva::sparkal::testdata {

inline constexpr size_t kTiles = size_t(kCityTiles) * kCityTiles;

/**
 * Packed as the game's files are: a run of repeats where a byte repeats,
 * literal bytes between, neither longer than its count can say.
 */
inline std::vector<uint8_t> pack(const std::vector<uint8_t> &in) {
    std::vector<uint8_t> out;
    size_t i = 0;
    while (i < in.size()) {
        size_t run = 1;
        while (i + run < in.size() && in[i + run] == in[i] && run < 128)
            run++;
        if (run >= 2) {
            out.push_back(uint8_t(run + 127));
            out.push_back(in[i]);
            i += run;
            continue;
        }
        size_t lit = 1;
        while (i + lit < in.size() && lit < 127 && !(i + lit + 1 < in.size() && in[i + lit] == in[i + lit + 1]))
            lit++;
        out.push_back(uint8_t(lit));
        out.insert(out.end(), in.begin() + std::ptrdiff_t(i), in.begin() + std::ptrdiff_t(i + lit));
        i += lit;
    }
    return out;
}

/** A chunk of a city built in a test: its id, and its bytes as stored. */
struct Chunk {
    std::string id;
    std::vector<uint8_t> data;
};

/** A `.sc2` file of `chunks`. */
inline std::vector<uint8_t> file(const std::vector<Chunk> &chunks) {
    std::vector<uint8_t> out = {'F', 'O', 'R', 'M', 0, 0, 0, 0, 'S', 'C', 'D', 'H'};
    for (const Chunk &c : chunks) {
        out.insert(out.end(), c.id.begin(), c.id.end());
        const size_t at = out.size();
        out.resize(at + 4);
        writeBE32(out.data() + at, uint32_t(c.data.size()));
        out.insert(out.end(), c.data.begin(), c.data.end());
    }
    writeBE32(out.data() + 4, uint32_t(out.size() - 8));
    return out;
}

/**
 * A city of the chunks the reader needs, called `name`: ground at 4 but a
 * hill at row 3, column 5 (12), a lake at 7, 9, a building at 1, 2
 * (0x1d), and two labels, "Mayor" and "streets start".
 */
inline std::vector<Chunk> city(const std::string &name) {
    std::vector<uint8_t> cnam(32, 0);
    cnam[0] = 31;
    std::memcpy(cnam.data() + 1, name.data(), std::min<size_t>(name.size(), 30));
    std::vector<uint8_t> altm(kTiles * 2, 0);
    for (size_t i = 0; i < kTiles; i++)
        altm[i * 2 + 1] = 4 | 0x40; // bit 6 isn't the altitude's
    altm[(size_t(3) * kCityTiles + 5) * 2 + 1] = 12;
    std::vector<uint8_t> ter(kTiles, 0);
    ter[size_t(7) * kCityTiles + 9] = 0x10;
    std::vector<uint8_t> bld(kTiles, 0);
    bld[size_t(1) * kCityTiles + 2] = 0x1d;
    std::vector<uint8_t> labels(256 * 25, 0);
    labels[0] = 5;
    std::memcpy(labels.data() + 1, "Mayor", 5);
    labels[25] = 13;
    std::memcpy(labels.data() + 26, "streets start", 13);
    return {{"CNAM", cnam},
            {"ALTM", altm},
            {"XTER", pack(ter)},
            {"XBLD", pack(bld)},
            {"XZON", pack(std::vector<uint8_t>(kTiles, 0))},
            {"XLAB", pack(labels)}};
}

} // namespace reluva::sparkal::testdata
