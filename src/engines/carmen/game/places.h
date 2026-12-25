// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/formats/place.h"
#include "engines/carmen/game/chance.h"

#include <span>
#include <string>
#include <utility>
#include <vector>

namespace reluva::carmen {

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
    const Joins &joins() const { return _joins; }
    /** Joins them as a saved case has them, for the rest of the run. */
    void rejoin(Joins joins) { _joins = std::move(joins); }

private:
    std::vector<Place> _headers;
    Joins _joins;
};

} // namespace reluva::carmen
