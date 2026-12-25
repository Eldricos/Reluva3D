// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Values the game uses as they come, so a saved game's have to make sense:
// a load fails on one no sound save holds, and leaves one that does no harm.

#pragma once

#include <cmath>
#include <cstdint>
#include <type_traits>

#include "common/serializer.h"

namespace reluva::stgenerations {

/**
 * More than any place, size, speed or angle comes to, either side of 0: twice
 * what 16.16 holds, which levels and scripts give them in. The renderer's
 * pixels still fit an int.
 */
inline constexpr double kMostSaved = 65536;

/** More than anything that adds up as long as the game is played comes to. */
inline constexpr double kMostAddedUp = 1e12;

/** Syncs an integer in its own size; a load fails unless it's `low` to `high`, and leaves `low`. */
template<typename T>
void syncRange(Serializer &s, T &value, std::type_identity_t<T> low, std::type_identity_t<T> high) {
    s.syncAsInt(value, int(sizeof value));
    if (s.isLoading() && (value < low || value > high)) {
        s.fail();
        value = low;
    }
}

/** Syncs a double; a load fails unless it's at most `most` either side of 0 (NaN isn't), and leaves 0. */
inline void syncWithin(Serializer &s, double &value, double most = kMostSaved) {
    s.syncAsDouble(value);
    if (s.isLoading() && !(std::fabs(value) <= most)) {
        s.fail();
        value = 0;
    }
}

} // namespace reluva::stgenerations
