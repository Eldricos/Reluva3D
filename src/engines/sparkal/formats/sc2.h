// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::sparkal {

/** A city's tiles across and down (docs/engines/sparkal/games/streets/formats/sc2.md). */
inline constexpr int kCityTiles = 128;

/** One of a city's chunks: its four-letter id, and its bytes unpacked. */
struct Sc2Chunk {
    std::string id;
    std::vector<uint8_t> data;
};

/**
 * Unpacks a chunk's run-length coding: a byte of 1 to 127 is that many
 * bytes as they are, one of 129 to 255 the next byte that many times less
 * 127.
 * @return None if a run is 0 or 128, which no file has, or goes past the end.
 */
std::optional<std::vector<uint8_t>> unpackSc2(const uint8_t *data, size_t size);

/**
 * A SimCity 2000 city, as Streets of SimCity reads its cities: its name
 * and labels, and its 128 by 128 tiles' grids. Tiles are given in the
 * file's order, `row` by `row` of `column`s, the same for every grid;
 * which way the game lays them out in its world isn't known yet.
 */
class Sc2City {
public:
    /** Reads a `.sc2` file. */
    Error open(const std::filesystem::path &path);
    /** Reads a city from its file's bytes; every chunk the reader knows must unpack to its size. */
    Error read(const std::vector<uint8_t> &bytes);

    /** The name its CNAM chunk gives. */
    const std::string &name() const { return _name; }
    /** Every chunk, in the file's order: packed ones unpacked, CNAM and ALTM as they are. */
    const std::vector<Sc2Chunk> &chunks() const { return _chunks; }
    /** The chunk with `id`, or null. */
    const Sc2Chunk *chunk(std::string_view id) const;

    /** The ground's height, 0 to 31: ALTM's low five bits. */
    int altitude(int row, int column) const;
    /** A tile's byte of XTER (the ground's shape and water), XBLD (what's built) or XZON (its zone). */
    ///@{
    uint8_t terrain(int row, int column) const { return tile("XTER", row, column); }
    uint8_t building(int row, int column) const { return tile("XBLD", row, column); }
    uint8_t zone(int row, int column) const { return tile("XZON", row, column); }
    ///@}
    /**
     * Whether water covers the tile, by its XTER code: 0x10 to 0x3E (the
     * ground under water, or water on it, or a waterfall) and 0x40 to 0x45
     * (canals and bays) are water, 0x00 to 0x0D dry land (formats/sc2.md).
     */
    bool water(int row, int column) const {
        const uint8_t t = terrain(row, column);
        return (t >= 0x10 && t <= 0x3e) || (t >= 0x40 && t <= 0x45);
    }

    /** The 256 labels of XLAB (the mayor's name first, then the city's signs), empty where unused. */
    const std::vector<std::string> &labels() const { return _labels; }

private:
    // A tile's byte of a grid chunk; 0 outside the city.
    uint8_t tile(std::string_view id, int row, int column) const;

    std::string _name;
    std::vector<Sc2Chunk> _chunks;
    std::vector<std::string> _labels;
};

} // namespace reluva::sparkal
