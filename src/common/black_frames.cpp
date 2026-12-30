// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/black_frames.h"

#include <cmath>

namespace reluva::black_frames {

int count(double refreshHz, int rate) {
    if (!(refreshHz >= kLowestRefresh) || refreshHz > 1000)
        return 0;
    const double aim = rate > 0 ? rate : kDefaultRate;
    // Refreshes a picture takes, picture and black ones together; halves
    // round down, to the faster rate.
    const auto refreshes = static_cast<int>(std::ceil(refreshHz / aim - 0.5));
    return refreshes > 1 ? refreshes - 1 : 0;
}

double shownRate(double refreshHz, int black) {
    return black >= 0 ? refreshHz / (black + 1) : 0;
}

} // namespace reluva::black_frames
