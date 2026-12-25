// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/formats/picture.h"
#include "engines/carmen/formats/resources.h"
#include "engines/carmen/formats/text.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::carmen {

constexpr int kPlaces = 48;

/** The id of a place's first resource; the others follow it. */
constexpr uint16_t placeId(int index) {
    return uint16_t(1000 + index * 100);
}

/** From how many of the others each place can be reached, at most. */
constexpr int kMostJoins = 4;

/** For each place those that can be reached from it, by their numbers, in the order the chart has them. */
using Joins = std::vector<std::vector<int>>;

/** Words that go with a year, still to be written out. */
struct Dated {
    int year = 0;
    std::string words;
};

/** A country in one of the four eras (docs/engines/carmen/formats/places.md). */
struct Place {
    int era = 0;           // 0 to 3
    int objectPalette = 0; // which of the objects' palettes the pictured one is in
    std::string country;
    Colors colors{};
    Picture picture;
    TextList descriptions;
    std::vector<Dated> treasures;
    std::array<std::vector<Dated>, 2> clues;
    std::vector<Dated> objects; // that point to the place, by their names alone
    /** Another object, which is shown, and the hints it gives of where and when it's from. */
    struct {
        Picture picture;
        int year = 0;
        std::string name;
        std::string where;
        std::string when;
    } shown;
};

/** Reads a place, 0 to 47, from COUNTRY.DAT. */
Error readPlace(const ResourceFile &file, int index, Place &out);

/** What the place's first resource says, which is all the game keeps of every place: its era, palette and country. */
Error readPlaceHeader(std::span<const uint8_t> data, Place &out);

} // namespace reluva::carmen
