// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/places.h"

#include "engines/carmen/formats/agents.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

// Two places aren't joined if one can already be reached from the other in so many trips (031b:00f8).
constexpr int kNear = 4;

// By 031b:01b5.
bool within(const Joins &joins, int from, int to, int trips) {
    return from == to || (trips && std::ranges::any_of(joins[size_t(from)],
                                                       [&](int next) { return within(joins, next, to, trips - 1); }));
}

// In order of their names; places of one country stay in the order that the original's sort leaves them in, a quicksort
// that starts from the first (138d:1356).
void sortByName(std::span<int> places, std::span<const std::string> countries) {
    const auto after = [&](int a, int b) { return nameBefore(countries[size_t(b)], countries[size_t(a)]); };
    if (std::ranges::is_sorted(places, [&](int a, int b) { return after(b, a); }))
        return;
    const auto sort = [&](const auto &self, std::span<int> part) -> void {
        if (part.size() < 2)
            return;
        size_t up = 0;
        size_t down = part.size();
        for (;;) {
            do
                ++up;
            while (up < part.size() - 1 && !after(part[up], part[0]));
            do
                --down;
            while (down > 0 && !after(part[0], part[down]));
            if (up >= down)
                break;
            std::swap(part[up], part[down]);
        }
        std::swap(part[0], part[down]);
        self(self, part.first(down));
        self(self, part.subspan(down + 1));
    };
    sort(sort, places);
}

} // namespace

// By 031b:0096.
Joins joinPlaces(std::span<const std::string> countries, Chance &chance) {
    const int count = int(countries.size());
    Joins joins(countries.size());
    for (int wanted = 1; wanted <= kMostJoins; ++wanted)
        for (int place = 0; place < count; ++place) {
            if (int(joins[size_t(place)].size()) >= wanted)
                continue;
            const int first = (place + chance.upTo(count - 2) + 1) % count;
            int other = first;
            do {
                if (joins[size_t(other)].size() < kMostJoins && !within(joins, other, place, kNear)) {
                    joins[size_t(place)].push_back(other);
                    joins[size_t(other)].push_back(place);
                    break;
                }
                other = (other + 1) % count;
            } while (other != first);
        }
    for (std::vector<int> &others : joins)
        sortByName(others, countries);
    return joins;
}

Error Places::open(const ResourceFile &file, Chance &chance) {
    std::vector<Place> headers(kPlaces);
    std::vector<std::string> countries;
    for (int i = 0; i < kPlaces; ++i) {
        if (Error err = readPlaceHeader(file.get(placeId(i)), headers[size_t(i)]))
            return err;
        countries.push_back(headers[size_t(i)].country);
    }
    _headers = std::move(headers);
    _joins = joinPlaces(countries, chance);
    return Error::success();
}

} // namespace reluva::carmen
