// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/formats/saved_case.h"

#include "common/bytes.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

// Where what's known of a case is, then its places (DS:36e2, 0349:07cb).
enum Field : size_t {
    kHours,
    kThief,
    kMoves,
    kMoved,
    kWarrant,
    kTreasure,
    kYear,
    kEvidence = 9,
    kTold = 14,
    kHere = 16,
    kScene,
    kHideout,
    kLast,
    kJoins,
};

// The thief can't go back to where they've just been, so they need another way on.
constexpr size_t kFewestJoins = 2;

// A place is written as the first of its ids, in hundreds.
constexpr int kPlaceUnit = 100;

uint8_t written(int place) {
    return uint8_t(placeId(place) / kPlaceUnit);
}

// Its number, or -1 if there's no such place.
int read(uint8_t byte) {
    const int place = byte - written(0);
    return place >= 0 && place < kPlaces ? place : -1;
}

// Whether a place's joins lead to others, and to no place twice.
bool sound(const std::vector<int> &joins, int place) {
    return joins.size() >= kFewestJoins && std::ranges::all_of(joins, [&](int to) {
               return to >= 0 && to != place && std::ranges::count(joins, to) == 1;
           });
}

} // namespace

Error readSavedCase(std::span<const uint8_t> data, SavedCase &out) {
    if (data.size() < kSavedCaseSize)
        return Error::fail("The saved case isn't whole");
    SavedCase saved;
    saved.hours = data[kHours];
    saved.thief = data[kThief] - 1;
    saved.moves = data[kMoves];
    saved.moved = data[kMoved];
    saved.warrant = data[kWarrant];
    saved.treasure = data[kTreasure] - 1;
    saved.year = readLE16(&data[kYear]);
    std::ranges::copy(data.subspan(kEvidence, kTraits), saved.evidence.begin());
    saved.told = readLE16(&data[kTold]);
    if (saved.hours > kMostHours || saved.thief < 0 || saved.thief >= kSuspects || saved.moved > saved.moves ||
        saved.warrant > kSuspects || saved.treasure < 0)
        return Error::fail("The saved case has something in it that there can't be");
    saved.here = read(data[kHere]);
    saved.scene = read(data[kScene]);
    saved.hideout = read(data[kHideout]);
    saved.last = read(data[kLast]);
    if (saved.here < 0 || saved.scene < 0 || saved.hideout < 0 || saved.last < 0)
        return Error::fail("The saved case is at a place there isn't");
    size_t at = kJoins;
    for (int place = 0; place < kPlaces; ++place) {
        const size_t count = data[at++];
        std::vector<int> &joins = saved.joins.emplace_back();
        // There's room for all, as each place before had no more than its share.
        for (size_t i = 0; i < std::min(count, size_t(kMostJoins)); ++i)
            joins.push_back(read(data[at++]));
        if (count > size_t(kMostJoins) || !sound(joins, place))
            return Error::fail("The saved case has places that aren't joined as they should be");
    }
    out = std::move(saved);
    return Error::success();
}

std::vector<uint8_t> writeSavedCase(const SavedCase &saved) {
    std::vector<uint8_t> out(kSavedCaseSize);
    out[kHours] = uint8_t(saved.hours);
    out[kThief] = uint8_t(saved.thief + 1);
    out[kMoves] = uint8_t(saved.moves);
    out[kMoved] = uint8_t(saved.moved);
    out[kWarrant] = uint8_t(saved.warrant);
    out[kTreasure] = uint8_t(saved.treasure + 1);
    writeLE16(&out[kYear], uint16_t(saved.year));
    std::ranges::transform(saved.evidence, out.begin() + kEvidence, [](int value) { return uint8_t(value); });
    writeLE16(&out[kTold], saved.told);
    out[kHere] = written(saved.here);
    out[kScene] = written(saved.scene);
    out[kHideout] = written(saved.hideout);
    out[kLast] = written(saved.last);
    size_t at = kJoins;
    for (const std::vector<int> &joins : saved.joins) {
        out[at++] = uint8_t(joins.size());
        for (const int join : joins)
            out[at++] = written(join);
    }
    return out;
}

} // namespace reluva::carmen
