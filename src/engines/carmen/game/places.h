// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/formats/place.h"
#include "engines/carmen/game/chance.h"

#include <span>
#include <string>
#include <vector>

namespace reluva::carmen {

/** From how many of the others each place can be reached, at most. */
constexpr int kMostJoins = 4;

/** For each place those that can be reached from it, by their numbers, in the order the chart has them. */
using Joins = std::vector<std::vector<int>>;

/**
 * Joins the places at random, as a run of the game begins: each with four
 * others, or fewer where none is left that isn't near it already
 * (docs/engines/carmen/systems/case.md).
 * @param countries The places' names, which the chart's order goes by.
 */
Joins joinPlaces(std::span<const std::string> countries, Chance &chance);

/** What the game keeps of every place for as long as it runs, and which can be reached from which. */
class Places {
public:
    /** Reads them, and joins them anew. */
    Error open(const ResourceFile &file, Chance &chance);

    /** Its era, palette and country only. */
    const Place &operator[](int place) const { return _headers.at(size_t(place)); }
    const std::vector<int> &from(int place) const { return _joins.at(size_t(place)); }

private:
    std::vector<Place> _headers;
    Joins _joins;
};

} // namespace reluva::carmen
