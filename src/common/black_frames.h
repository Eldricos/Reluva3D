// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::black_frames {

/** The slowest display it's used on: 120 Hz, and 119.88 Hz's NTSC-rate panels. */
constexpr double kLowestRefresh = 119;
/** The rate it aims for when the game's settings name none. */
constexpr int kDefaultRate = 60;

/**
 * How many black refreshes follow each of the game's pictures on a
 * display refreshing `refreshHz` times a second, so that a picture and
 * its black ones come as near `rate` a second as whole refreshes allow
 * (kDefaultRate where `rate` is 0 or less); 0 below kLowestRefresh, or
 * where the nearest is a picture every refresh.
 */
int count(double refreshHz, int rate);

/** The pictures a second shown with `black` black refreshes after each. */
double shownRate(double refreshHz, int black);

} // namespace reluva::black_frames
