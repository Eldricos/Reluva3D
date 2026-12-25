// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/vorticons/episode.h"

#include <array>

namespace reluva::keen::vorticons::episode2 {

/** Episode 2, "The Earth Explodes". */
const Episode &episode();

/** The levels with a weapon aimed at a city, in the order of Progress::cities. */
constexpr std::array<int, 8> kCityLevels = {4, 6, 7, 9, 11, 13, 15, 16};

} // namespace reluva::keen::vorticons::episode2
